// Tests the AO3 indexer (src/ao3_library.h + ao3_epub) on the epubs made by make_ao3_books.py.
//   test_ao3_library BOOKS_DIR DATA_DIR
#include "ao3_library.h"

#include <cstdio>
#include <string>

static int failures = 0;
#define CHECK(cond)                                       \
  do {                                                    \
    if (!(cond)) {                                        \
      std::printf("FAIL line %d: %s\n", __LINE__, #cond); \
      ++failures;                                         \
    }                                                     \
  } while (0)

static void indexAll(cindro3::Ao3Library& lib, const std::string& folder) {
  lib.begin(folder);
  while (lib.step()) {
  }
}

int main(int argc, char** argv) {
  if (argc != 3 && argc != 4) {
    std::fprintf(stderr, "usage: %s BOOKS_DIR DATA_DIR [EXTRAS_DIR]\n", argv[0]);
    return 2;
  }
  const std::string books = argv[1], data = argv[2];
  cindro3::Ao3Library lib;
  lib.setFolder(data);
  std::remove(lib.indexPath().c_str());
  std::remove(lib.failuresPath().c_str());
  std::remove(lib.marksPath().c_str());

  // First run: 4 fics (one in a sub-folder), 1 plain book, 1 broken; the hidden "._" copy is skipped.
  indexAll(lib, books);
  CHECK(lib.run.total == 6);
  CHECK(lib.run.added == 4);
  CHECK(lib.run.notAo3 == 1);
  CHECK(lib.run.failed == 1);
  CHECK(lib.ficCount() == 4);
  const cindro3::Ao3Entry* tide = lib.find(books + "/Lantern Tide.epub");
  CHECK(tide && tide->kind == cindro3::Ao3Entry::Fic);
  if (tide) {
    CHECK(tide->fic.title == "Lantern Tide");
    CHECK(tide->fic.rating == 'G');
    CHECK(tide->fic.words == 4200);
    CHECK(tide->fic.complete);
  }
  const cindro3::Ao3Entry* clock = lib.find(books + "/Under the Clocktower.epub");
  CHECK(clock && clock->fic.chapters == 5 && clock->fic.chaptersTotal == 0 && !clock->fic.complete);
  CHECK(clock && clock->fic.series == "Gears Series" && clock->fic.seriesPart == 2);
  CHECK(lib.find(books + "/Longfic/The Long Road Home.epub") != nullptr);
  const cindro3::Ao3Entry* cranes = lib.find(books + "/Paper Cranes.epub");
  CHECK(cranes && cranes->fic.fandom() == "Folded Worlds" && cranes->fic.rating == 'M');
  const cindro3::Ao3Entry* broken = lib.find(books + "/Broken.epub");
  CHECK(broken && broken->kind == cindro3::Ao3Entry::Failed && !broken->failure.empty());
  CHECK(broken && broken->fic.title == "Broken");  // listed by its file name
  const cindro3::Ao3Entry* plain = lib.find(books + "/Plain Book.epub");
  CHECK(plain && plain->kind == cindro3::Ao3Entry::Other && plain->fic.title == "Plain Book");  // from its OPF
  CHECK(plain && plain->fic.words == 2 && plain->fic.chapters == 1);  // "Chapter one." counted from the book
  CHECK(lib.find(books + "/._Lantern Tide.epub") == nullptr);
  CHECK(lib.failed().size() == 1);

  // Your status survives saving and loading.
  if (cindro3::Ao3Entry* e = lib.find(books + "/Lantern Tide.epub")) {
    e->status = 2;
    e->favorite = true;
  }
  CHECK(lib.save());
  cindro3::Ao3Library again;
  again.setFolder(data);
  CHECK(again.load());
  CHECK(again.entries.size() == lib.entries.size());
  const cindro3::Ao3Entry* back = again.find(books + "/Lantern Tide.epub");
  CHECK(back && back->status == 2 && back->favorite && back->fic.title == "Lantern Tide");
  const cindro3::Ao3Entry* clock2 = again.find(books + "/Under the Clocktower.epub");
  CHECK(clock2 && clock2->fic.relationships.size() == 1 && clock2->fic.tags.size() == 2 &&
        clock2->fic.summary == "A made-up summary.");

  // A status change saves only the small marks file, and loading puts it over the index (which
  // still has the old status).
  if (cindro3::Ao3Entry* e = again.find(books + "/Under the Clocktower.epub")) e->status = 3;
  CHECK(again.saveMarks());
  {
    cindro3::Ao3Library third;
    third.setFolder(data);
    CHECK(third.load());
    const cindro3::Ao3Entry* c = third.find(books + "/Under the Clocktower.epub");
    const cindro3::Ao3Entry* t = third.find(books + "/Lantern Tide.epub");
    CHECK(c && c->status == 3 && !c->favorite);
    CHECK(t && t->status == 2 && t->favorite);
  }
  // An index from before the marks file: its own status columns count, until the next save.
  std::remove(again.marksPath().c_str());
  {
    cindro3::Ao3Library old;
    old.setFolder(data);
    CHECK(old.load());
    const cindro3::Ao3Entry* c = old.find(books + "/Under the Clocktower.epub");
    const cindro3::Ao3Entry* t = old.find(books + "/Lantern Tide.epub");
    CHECK(c && c->status == 0);  // the index was saved before it changed
    CHECK(t && t->status == 2 && t->favorite);
  }
  CHECK(again.save());  // writes the marks file again, with every status
  {
    cindro3::Ao3Library fourth;
    fourth.setFolder(data);
    CHECK(fourth.load());
    const cindro3::Ao3Entry* c = fourth.find(books + "/Under the Clocktower.epub");
    CHECK(c && c->status == 3);
  }

  // Second run: nothing changed, so nothing is read again (the broken book is retried).
  indexAll(again, books);
  CHECK(again.run.unchanged == 5);
  CHECK(again.run.failed == 1);
  CHECK(again.run.added == 0 && again.run.changed == 0);

  // A changed book is read again and keeps your status; a book that's gone is dropped.
  {
    FILE* f = std::fopen((books + "/Lantern Tide.epub").c_str(), "ab");  // grows the file (zip still readable)
    if (f) {
      std::fputs("\n", f);
      std::fclose(f);
    }
  }
  std::remove((books + "/Paper Cranes.epub").c_str());
  indexAll(again, books);
  CHECK(again.run.changed == 1);
  CHECK(again.run.removed == 1);
  CHECK(again.find(books + "/Paper Cranes.epub") == nullptr);
  const cindro3::Ao3Entry* kept = again.find(books + "/Lantern Tide.epub");
  CHECK(kept && kept->kind == cindro3::Ao3Entry::Fic && kept->status == 2 && kept->favorite);
  CHECK(again.ficCount() == 3);

  // Deleting a book leaves no trace in the AO3 Library's files: not in the index, not in failures.log.
  {
    const auto readAll = [](const std::string& p) {
      std::string out;
      if (FILE* f = std::fopen(p.c_str(), "r")) {
        char buf[4096];
        size_t n;
        while ((n = std::fread(buf, 1, sizeof(buf), f)) > 0) out.append(buf, n);
        std::fclose(f);
      }
      return out;
    };
    const std::string broken = books + "/Broken.epub";
    CHECK(readAll(again.failuresPath()).find(broken) != std::string::npos);
    again.forget(broken);
    CHECK(again.save());
    CHECK(readAll(again.failuresPath()).find(broken) == std::string::npos);
    CHECK(readAll(again.indexPath()).find(broken) == std::string::npos);
    const std::string tide = books + "/Lantern Tide.epub";
    CHECK(readAll(again.marksPath()).find(tide) != std::string::npos);  // a marked fic is in the marks
    again.forget(tide);
    CHECK(again.save());
    CHECK(readAll(again.marksPath()).find(tide) == std::string::npos);  // and leaves them when deleted
    CHECK(readAll(again.indexPath()).find(tide) == std::string::npos);
    CHECK(again.find(books + "/Longfic/The Long Road Home.epub") != nullptr);  // the others stay
  }

  // Books a strict quick read trips on are only called unreadable if the book engine can't open
  // them either: obfuscated fonts are fine, a huge zip directory gets a second look, real DRM isn't.
  if (argc == 4) {
    const std::string extras = argv[3];
    cindro3::Ao3Library ex;
    ex.setFolder(data + "/extras-data");
    std::remove(ex.indexPath().c_str());
    ex.begin(extras);
    while (ex.step()) {
    }
    CHECK(ex.run.total == 3 && ex.run.failed == 1 && ex.run.notAo3 == 2);
    const cindro3::Ao3Entry* fonts = ex.find(extras + "/Fonts Only.epub");
    CHECK(fonts && fonts->kind == cindro3::Ao3Entry::Other && fonts->fic.title == "Fonts Only" &&
          fonts->fic.author == "Ann Author" && fonts->fic.words == 122 && fonts->fic.chapters == 1);
    const cindro3::Ao3Entry* locked = ex.find(extras + "/Locked.epub");
    CHECK(locked && locked->kind == cindro3::Ao3Entry::Failed && locked->failure == "DRM-protected");
    const cindro3::Ao3Entry* many = ex.find(extras + "/Many Files.epub");
    CHECK(many && many->kind == cindro3::Ao3Entry::Other && many->fic.title == "Many Files" &&
          many->fic.author == "Ann Author" && many->fic.words == 122 && many->fic.chapters == 1);
    CHECK(ex.secondLooks() == 1);  // Many Files, by the engine
  }

  // For Later: a queue of up to 10 (status Marked for Later), in order; deleting a book takes it off.
  {
    cindro3::Ao3Library q;
    q.setFolder(data + "/later-data");
    std::remove(q.laterPath().c_str());
    q.entries.push_back(cindro3::Ao3Entry());
    q.entries.back().fic.path = "/b/0.epub";
    q.entries.back().kind = cindro3::Ao3Entry::Fic;
    for (int i = 0; i < 10; ++i) CHECK(q.addLater("/b/" + std::to_string(i) + ".epub"));
    CHECK(!q.addLater("/b/10.epub"));  // full
    CHECK(!q.addLater("/b/3.epub"));   // already in
    CHECK(q.find("/b/0.epub")->status == 5 && q.laterPosition("/b/3.epub") == 4);
    CHECK(q.removeLater("/b/0.epub") && q.find("/b/0.epub")->status == 0 && q.laterPosition("/b/3.epub") == 3);
    CHECK(q.saveLater());
    cindro3::Ao3Library r;
    r.setFolder(data + "/later-data");
    r.loadLater();
    CHECK(r.later.size() == 9 && r.later.front() == "/b/1.epub");
    r.forget("/b/5.epub");  // deleted for good: off the queue too
    cindro3::Ao3Library s2;
    s2.setFolder(data + "/later-data");
    s2.loadLater();
    CHECK(s2.later.size() == 8 && s2.laterPosition("/b/5.epub") == 0);
  }

  // The whole drive: every readable book outside the system folders (documents/ and your own
  // folders), none inside them (koreader/, system/, cindro3/, extensions/), nor hidden or .sdr ones.
  {
    const std::string root = data + "/device";
    const auto copy = [](const std::string& from, const std::string& to) {
      cindro3::makeFolders(to.substr(0, to.rfind('/')));
      FILE* in = std::fopen(from.c_str(), "rb");
      FILE* out = std::fopen(to.c_str(), "wb");
      if (in && out) {
        char buf[16384];
        size_t n;
        while ((n = std::fread(buf, 1, sizeof(buf), in)) > 0) std::fwrite(buf, 1, n, out);
      }
      if (in) std::fclose(in);
      if (out) std::fclose(out);
    };
    const std::string fic = books + "/Lantern Tide.epub";
    for (const char* where : {"documents/A.epub", "Books/Nested/B.epub", "koreader/help/C.epub", "system/D.epub",
                              "cindro3/E.epub", "extensions/F.epub", ".hidden/G.epub", "System Volume Information/H.epub",
                              "documents/A.sdr/I.epub", "KOReader/J.epub"})
      copy(fic, root + "/" + where);
    if (FILE* t = std::fopen((root + "/Books/notes.txt").c_str(), "w")) {
      std::fputs("Chapter 1\nSome words here.\n", t);
      std::fclose(t);
    }
    cindro3::Ao3Library dev;
    dev.setFolder(data + "/device-data");
    std::remove(dev.indexPath().c_str());
    dev.begin(root, true);
    while (dev.step()) {
    }
    CHECK(dev.run.total == 3);
    CHECK(dev.find(root + "/documents/A.epub") && dev.find(root + "/Books/Nested/B.epub") &&
          dev.find(root + "/Books/notes.txt"));
    const cindro3::Ao3Entry* txt = dev.find(root + "/Books/notes.txt");
    CHECK(txt && txt->kind == cindro3::Ao3Entry::Other && txt->fic.words == 5 && txt->fic.chapters == 1);
  }

  {  // Reindex Book while a pass is still waiting (its screen left part-done): the pass carries on.
    cindro3::Ao3Library paused;
    paused.setFolder(data + "/paused-data");
    paused.begin(books);
    const size_t total = paused.run.total;
    CHECK(paused.step());  // one book done, the rest still queued
    const size_t done = paused.run.done;
    paused.reindex(books + "/Lantern Tide.epub");
    CHECK(paused.busy());
    CHECK(paused.run.total == total && paused.run.done == done);
    while (paused.step()) {
    }
    CHECK(paused.run.done == total);
    cindro3::Ao3Library whole;  // the same folder indexed without a pause finds the same fics
    whole.setFolder(data + "/whole-data");
    indexAll(whole, books);
    CHECK(paused.ficCount() == whole.ficCount() && whole.ficCount() > 0);
  }

  if (failures == 0) std::printf("ao3 library: all tests passed\n");
  return failures == 0 ? 0 : 1;
}
