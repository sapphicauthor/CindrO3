// kindle_sync: copy files to and from the Kindle over MTP, all in ONE connection.
//
// The Paperwhite 2024 leaves USB mode as soon as an MTP session closes, so the usual mtp-* tools
// (one session per command) only get one go per plug-in. This tool runs a whole list of commands in
// a single session. Paths on the Kindle are like /kmc/kpm/packages (the USB root is /mnt/us).
//
// Build:  cc -O2 -o kindle_sync tools/kindle_sync.c $(pkg-config --cflags --libs libmtp)
// Use:    kindle_sync COMMANDS_FILE        (one command per line)
//
//   ls   /remote/folder                 list a folder
//   get  /remote/file   local_file      download
//   getdir /remote/folder local_folder download a whole folder (and its folders)
// Names with spaces go in "double quotes".
//   put  local_file     /remote/file    upload (replaces an existing file)
//   putdir local_dir    /remote/folder  upload a folder recursively (creates folders, replaces files)
//   unputdir local_dir  /remote/folder  take back a putdir: delete the files local_dir has (and
//                                       their .sdr folders) from the folder, then the folder itself if
//                                       that leaves it empty. Anything else in it stays, and is only
//                                       counted, never named: what's on the Kindle is private.
//   mkdir /remote/folder                create a folder (and its parents)
//
// Lines starting with # are comments. Stops at the first failed command.
#include <dirent.h>
#include <libmtp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static LIBMTP_mtpdevice_t *dev;
static uint32_t storage;

// Finds the child called `name` in folder `parent`; returns its id, or 0. *is_folder tells which.
static uint32_t child(uint32_t parent, const char *name, int *is_folder) {
  uint32_t found = 0;
  LIBMTP_file_t *list = LIBMTP_Get_Files_And_Folders(dev, storage, parent);
  for (LIBMTP_file_t *f = list; f; f = f->next) {
    if (!found && f->filename && strcmp(f->filename, name) == 0) {
      found = f->item_id;
      if (is_folder) *is_folder = f->filetype == LIBMTP_FILETYPE_FOLDER;
    }
  }
  while (list) {
    LIBMTP_file_t *next = list->next;
    LIBMTP_destroy_file_t(list);
    list = next;
  }
  return found;
}

// Walks a /remote/path. Returns the id (LIBMTP_FILES_AND_FOLDERS_ROOT for "/"), or 0 if missing.
// With `create`, missing folders are made on the way.
static uint32_t walk(const char *path, int create) {
  uint32_t id = LIBMTP_FILES_AND_FOLDERS_ROOT;
  char *copy = strdup(path), *save = NULL;
  for (char *part = strtok_r(copy, "/", &save); part; part = strtok_r(NULL, "/", &save)) {
    int is_folder = 0;
    uint32_t next = child(id, part, &is_folder);
    if (!next && create) {
      next = LIBMTP_Create_Folder(dev, part, id == LIBMTP_FILES_AND_FOLDERS_ROOT ? 0 : id, storage);
      if (!next) {
        fprintf(stderr, "could not create folder %s\n", part);
        LIBMTP_Dump_Errorstack(dev);
        LIBMTP_Clear_Errorstack(dev);
      }
    }
    if (!next) {
      free(copy);
      return 0;
    }
    id = next;
  }
  free(copy);
  return id;
}

static void split(const char *path, char *dir, char *base) {
  const char *slash = strrchr(path, '/');
  if (!slash || slash == path) {
    strcpy(dir, "/");
  } else {
    memcpy(dir, path, (size_t)(slash - path));
    dir[slash - path] = 0;
  }
  strcpy(base, slash ? slash + 1 : path);
}

static int cmd_ls(const char *path) {
  uint32_t id = walk(path, 0);
  if (!id) return fprintf(stderr, "no such folder: %s\n", path), 1;
  LIBMTP_file_t *list = LIBMTP_Get_Files_And_Folders(dev, storage, id);
  printf("%s:\n", path);
  for (LIBMTP_file_t *f = list; f; f = f->next) {
    printf("  %s%s  %llu\n", f->filename, f->filetype == LIBMTP_FILETYPE_FOLDER ? "/" : "",
           (unsigned long long)f->filesize);
  }
  while (list) {
    LIBMTP_file_t *next = list->next;
    LIBMTP_destroy_file_t(list);
    list = next;
  }
  return 0;
}

static int cmd_get(const char *remote, const char *local) {
  uint32_t id = walk(remote, 0);
  if (!id) return fprintf(stderr, "no such file: %s\n", remote), 1;
  if (LIBMTP_Get_File_To_File(dev, id, local, NULL, NULL) != 0) {
    LIBMTP_Dump_Errorstack(dev);
    LIBMTP_Clear_Errorstack(dev);
    return 1;
  }
  printf("got %s -> %s\n", remote, local);
  return 0;
}

static int cmd_put(const char *local, const char *remote) {
  struct stat st;
  if (stat(local, &st) != 0) return fprintf(stderr, "no local file %s\n", local), 1;
  char dir[1024], base[256];
  split(remote, dir, base);
  uint32_t parent = walk(dir, 1);
  if (!parent) return fprintf(stderr, "no folder %s\n", dir), 1;
  int is_folder = 0;
  uint32_t existing = child(parent, base, &is_folder);
  if (existing && !is_folder) LIBMTP_Delete_Object(dev, existing);
  LIBMTP_file_t *f = LIBMTP_new_file_t();
  f->filename = strdup(base);
  f->filesize = (uint64_t)st.st_size;
  f->filetype = LIBMTP_FILETYPE_UNKNOWN;
  f->parent_id = parent == LIBMTP_FILES_AND_FOLDERS_ROOT ? 0 : parent;
  f->storage_id = storage;
  int ret = LIBMTP_Send_File_From_File(dev, local, f, NULL, NULL);
  LIBMTP_destroy_file_t(f);
  if (ret != 0) {
    LIBMTP_Dump_Errorstack(dev);
    LIBMTP_Clear_Errorstack(dev);
    return 1;
  }
  printf("put %s -> %s\n", local, remote);
  return 0;
}

static int cmd_putdir(const char *local, const char *remote) {
  if (!walk(remote, 1)) return fprintf(stderr, "could not make %s\n", remote), 1;
  DIR *d = opendir(local);
  if (!d) return fprintf(stderr, "no local folder %s\n", local), 1;
  int ret = 0;
  struct dirent *e;
  while (!ret && (e = readdir(d))) {
    if (e->d_name[0] == '.') continue;
    char lp[2048], rp[2048];
    snprintf(lp, sizeof lp, "%s/%s", local, e->d_name);
    snprintf(rp, sizeof rp, "%s/%s", remote, e->d_name);
    struct stat st;
    if (stat(lp, &st) != 0) continue;
    ret = S_ISDIR(st.st_mode) ? cmd_putdir(lp, rp) : cmd_put(lp, rp);
  }
  closedir(d);
  return ret;
}

static void free_list(LIBMTP_file_t *list) {
  while (list) {
    LIBMTP_file_t *next = list->next;
    LIBMTP_destroy_file_t(list);
    list = next;
  }
}

// Deletes a file, or a folder and everything in it.
static int remove_item(uint32_t id, int is_folder) {
  int ret = 0;
  if (is_folder) {
    LIBMTP_file_t *list = LIBMTP_Get_Files_And_Folders(dev, storage, id);
    for (LIBMTP_file_t *f = list; f && !ret; f = f->next)
      ret = remove_item(f->item_id, f->filetype == LIBMTP_FILETYPE_FOLDER);
    free_list(list);
  }
  if (!ret && LIBMTP_Delete_Object(dev, id) != 0) {
    LIBMTP_Dump_Errorstack(dev);
    LIBMTP_Clear_Errorstack(dev);
    ret = 1;
  }
  return ret;
}

// Whether the Kindle's `name` is the .sdr folder it keeps beside the local file `book` ("Book.sdr" or
// "Book.epub.sdr" for "Book.epub").
static int is_sidecar(const char *name, const char *book) {
  const size_t n = strlen(name), full = strlen(book);
  const char *dot = strrchr(book, '.');
  const size_t stem = dot ? (size_t)(dot - book) : full;
  if (n < 5 || strcmp(name + n - 4, ".sdr") != 0) return 0;
  return (n - 4 == stem || n - 4 == full) && strncmp(name, book, n - 4) == 0;
}

static int cmd_unputdir(const char *local, const char *remote) {
  uint32_t id = walk(remote, 0);
  if (!id) return printf("not on the Kindle: %s\n", remote), 0;
  if (id == LIBMTP_FILES_AND_FOLDERS_ROOT) return fprintf(stderr, "not from the top folder\n"), 1;
  int ret = 0, removed = 0, others = 0;
  LIBMTP_Clear_Errorstack(dev);
  LIBMTP_file_t *list = LIBMTP_Get_Files_And_Folders(dev, storage, id);
  if (LIBMTP_Get_Errorstack(dev)) {  // a list that failed isn't an empty folder
    LIBMTP_Dump_Errorstack(dev);
    LIBMTP_Clear_Errorstack(dev);
    free_list(list);
    return fprintf(stderr, "could not list %s\n", remote), 1;
  }
  for (LIBMTP_file_t *f = list; f && !ret; f = f->next) {
    const int is_folder = f->filetype == LIBMTP_FILETYPE_FOLDER;
    int ours = 0;
    DIR *d = opendir(local);
    if (!d) {
      free_list(list);
      return fprintf(stderr, "no local folder %s\n", local), 1;
    }
    struct dirent *e;
    while (f->filename && !ours && (e = readdir(d))) {
      if (e->d_name[0] == '.' || e->d_type == DT_DIR) continue;  // files only: folders stay
      ours = is_folder ? is_sidecar(f->filename, e->d_name) : strcmp(f->filename, e->d_name) == 0;
    }
    closedir(d);
    if (!ours) {
      ++others;
      continue;
    }
    ret = remove_item(f->item_id, is_folder);
    if (!ret && !is_folder) ++removed;
  }
  free_list(list);
  if (!ret && !others) ret = remove_item(id, 0);
  printf("removed %d files from %s; ", removed, remote);
  if (ret) printf("then stopped at an error\n");
  else if (others) printf("%d other items are still there\n", others);
  else printf("the folder is gone too\n");
  return ret;
}

// Copies a whole folder (and the folders inside it) from the Kindle to the Mac.
static int cmd_getdir(const char *remote, const char *local) {
  uint32_t id = walk(remote, 0);
  if (!id) return fprintf(stderr, "no such folder: %s\n", remote), 1;
  mkdir(local, 0755);
  LIBMTP_file_t *list = LIBMTP_Get_Files_And_Folders(dev, storage, id);
  int ret = 0;
  for (LIBMTP_file_t *f = list; f && !ret; f = f->next) {
    if (!f->filename || f->filename[0] == '.') continue;
    char lp[2048], rp[2048];
    snprintf(lp, sizeof lp, "%s/%s", local, f->filename);
    snprintf(rp, sizeof rp, "%s/%s", remote, f->filename);
    if (f->filetype == LIBMTP_FILETYPE_FOLDER) {
      ret = cmd_getdir(rp, lp);
    } else if (LIBMTP_Get_File_To_File(dev, f->item_id, lp, NULL, NULL) != 0) {
      LIBMTP_Dump_Errorstack(dev);
      LIBMTP_Clear_Errorstack(dev);
      ret = 1;
    }
  }
  while (list) {
    LIBMTP_file_t *next = list->next;
    LIBMTP_destroy_file_t(list);
    list = next;
  }
  if (!ret) printf("got folder %s -> %s\n", remote, local);
  return ret;
}

// Splits "cmd arg1 arg2" into its parts; an argument in "double quotes" may contain spaces.
static int split_args(const char *line, char *cmd, size_t cmdCap, char *a, char *b) {
  char *out[3] = {cmd, a, b};
  size_t caps[3] = {cmdCap, 2048, 2048};
  int n = 0;
  const char *p = line;
  while (n < 3) {
    while (*p == ' ' || *p == '\t') p++;
    if (!*p) break;
    size_t len = 0;
    if (*p == '"') {
      p++;
      while (*p && *p != '"') {
        if (len + 1 < caps[n]) out[n][len++] = *p;
        p++;
      }
      if (*p == '"') p++;
    } else {
      while (*p && *p != ' ' && *p != '\t') {
        if (len + 1 < caps[n]) out[n][len++] = *p;
        p++;
      }
    }
    out[n][len] = 0;
    n++;
  }
  return n;
}

int main(int argc, char **argv) {
  if (argc != 2) return fprintf(stderr, "usage: %s COMMANDS_FILE\n", argv[0]), 2;
  FILE *in = fopen(argv[1], "r");
  if (!in) return perror(argv[1]), 2;
  LIBMTP_Init();
  // Uncached: we walk folders one at a time instead of loading the whole tree first.
  LIBMTP_raw_device_t *raw = NULL;
  int count = 0;
  if (LIBMTP_Detect_Raw_Devices(&raw, &count) != LIBMTP_ERROR_NONE || count < 1) {
    return fprintf(stderr, "No Kindle found (plugged in, awake, Send to Kindle closed?)\n"), 1;
  }
  dev = LIBMTP_Open_Raw_Device_Uncached(&raw[0]);
  free(raw);
  if (!dev) return fprintf(stderr, "Could not open the Kindle\n"), 1;
  if (!dev->storage) LIBMTP_Get_Storage(dev, LIBMTP_STORAGE_SORTBY_NOTSORTED);
  storage = dev->storage ? dev->storage->id : 0;
  int ret = 0;
  char line[4096];
  while (!ret && fgets(line, sizeof line, in)) {
    line[strcspn(line, "\r\n")] = 0;
    if (!line[0] || line[0] == '#') continue;
    char cmd[16] = {0}, a[2048] = {0}, b[2048] = {0};
    if (split_args(line, cmd, sizeof cmd, a, b) < 2) continue;
    if (!strcmp(cmd, "ls")) ret = cmd_ls(a);
    else if (!strcmp(cmd, "get")) ret = cmd_get(a, b);
    else if (!strcmp(cmd, "put")) ret = cmd_put(a, b);
    else if (!strcmp(cmd, "putdir")) ret = cmd_putdir(a, b);
    else if (!strcmp(cmd, "getdir")) ret = cmd_getdir(a, b);
    else if (!strcmp(cmd, "unputdir")) ret = cmd_unputdir(a, b);
    else if (!strcmp(cmd, "mkdir")) ret = walk(a, 1) ? 0 : 1;
    else fprintf(stderr, "unknown command %s\n", cmd), ret = 1;
  }
  fclose(in);
  LIBMTP_Release_Device(dev);
  if (ret) fprintf(stderr, "stopped at: %s\n", line);
  return ret;
}
