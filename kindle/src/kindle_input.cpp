#include "kindle_input.h"

#include "rotation.h"

#include <dirent.h>
#include <fcntl.h>
#include <linux/input.h>
#include <poll.h>
#include <signal.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

namespace cindro3 {

uint32_t nowMs() {
  timespec ts{};
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return static_cast<uint32_t>(ts.tv_sec * 1000u + ts.tv_nsec / 1000000u);
}

KindleInput::~KindleInput() {
  if (touchFd_ >= 0) {
    ioctl(touchFd_, EVIOCGRAB, 0);
    close(touchFd_);
  }
  for (int i = 0; i < kPowerListeners; ++i) {
    if (powerFd_[i] >= 0) close(powerFd_[i]);
    if (powerPid_[i] > 0) {
      // SIGKILL, not SIGTERM: a listener blocked waiting for its next power event might not stop
      // politely, and waiting for it would stall closing the app.
      kill(powerPid_[i], SIGKILL);
      waitpid(powerPid_[i], nullptr, 0);
    }
  }
}

void pressPowerButton() {
  std::fprintf(stderr, "power: pressing the power button (back to sleep)\n");
  if (std::system("lipc-set-prop -i com.lab126.powerd powerButton 1 >/dev/null 2>&1") != 0) {
    std::system("powerd_test -p >/dev/null 2>&1");  // the fallback on older firmware
  }
}

std::string powerdState() {
  std::string out;
  if (FILE* f = popen("lipc-get-prop com.lab126.powerd state 2>/dev/null", "r")) {
    char buf[64];
    while (std::fgets(buf, sizeof(buf), f)) out += buf;
    pclose(f);
  }
  while (!out.empty() && (out.back() == '\n' || out.back() == '\r' || out.back() == ' ')) out.pop_back();
  return out;
}

// Starts `lipc-wait-event -m -s 0 com.lab126.powerd <event>` (-m = keep going,
// -s 0 = never time out), which prints a line per event, and returns the read end of its output.
static int watchPowerEvent(const char* event, int* pidOut) {
  int fds[2];
  if (pipe(fds) != 0) return -1;
  const pid_t pid = fork();
  if (pid == 0) {
    dup2(fds[1], STDOUT_FILENO);
    close(fds[0]);
    close(fds[1]);
    execlp("lipc-wait-event", "lipc-wait-event", "-m", "-s", "0", "com.lab126.powerd", event, (char*)nullptr);
    _exit(127);
  }
  close(fds[1]);
  if (pid < 0) {
    close(fds[0]);
    return -1;
  }
  *pidOut = pid;
  fcntl(fds[0], F_SETFL, O_NONBLOCK);
  return fds[0];
}

static bool hasAbs(int fd, int code, input_absinfo* info) {
  return ioctl(fd, EVIOCGABS(code), info) == 0 && info->maximum > info->minimum;
}

bool KindleInput::openTouch(int screenWidth, int screenHeight, bool swapAxes, bool mirrorX, bool mirrorY,
                            std::string* error) {
  swap_ = swapAxes;
  mirrorX_ = mirrorX;
  mirrorY_ = mirrorY;
  screenW_ = screenWidth;
  screenH_ = screenHeight;
  DIR* dir = opendir("/dev/input");
  if (!dir) {
    *error = "no /dev/input";
    return false;
  }
  // A touchscreen reports absolute positions: multi-touch (ABS_MT_POSITION_*) or a single point
  // (ABS_X/ABS_Y). A multi-touch device wins over a single-point one wherever it is in the list,
  // so a pen digitizer (single-point) is never taken for the touchscreen.
  struct Candidate {
    std::string path, name;
    bool mt = false, slots = false;
    int slotCount = 0;
    input_absinfo ax{}, ay{};
  };
  Candidate best;
  bool haveBest = false;
  while (dirent* entry = readdir(dir)) {
    if (std::strncmp(entry->d_name, "event", 5) != 0) continue;
    const std::string path = std::string("/dev/input/") + entry->d_name;
    const int fd = open(path.c_str(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0) continue;
    char name[64] = {};
    ioctl(fd, EVIOCGNAME(sizeof(name) - 1), name);
    Candidate c;
    c.path = path;
    c.name = name;
    input_absinfo slot{};
    c.mt = hasAbs(fd, ABS_MT_POSITION_X, &c.ax) && hasAbs(fd, ABS_MT_POSITION_Y, &c.ay);
    c.slots = c.mt && hasAbs(fd, ABS_MT_SLOT, &slot);
    c.slotCount = c.slots ? slot.maximum + 1 : 0;
    const bool st = !c.mt && hasAbs(fd, ABS_X, &c.ax) && hasAbs(fd, ABS_Y, &c.ay);
    close(fd);
    std::fprintf(stderr, "input: %s (%s)%s\n", path.c_str(), name,
                 c.mt ? (c.slots ? " multi-touch" : " multi-touch, no slots") : st ? " single-point" : "");
    if ((c.mt || st) && (!haveBest || (c.mt && !best.mt))) {
      best = c;
      haveBest = true;
    }
  }
  closedir(dir);
  if (!haveBest) {
    *error = "no touchscreen found in /dev/input";
    return false;
  }
  touchFd_ = open(best.path.c_str(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
  if (touchFd_ < 0) {
    *error = "could not open the touchscreen " + best.path;
    return false;
  }
  decoder_ = TouchDecoder(best.mt, best.slots);
  mt_ = best.mt;
  slots_ = best.slots ? best.slotCount : 0;
  {
    unsigned long keyBits[KEY_MAX / (8 * sizeof(unsigned long)) + 1] = {};
    const size_t bits = 8 * sizeof(unsigned long);
    hasBtnTouch_ = ioctl(touchFd_, EVIOCGBIT(EV_KEY, sizeof(keyBits)), keyBits) >= 0 &&
                   ((keyBits[BTN_TOUCH / bits] >> (BTN_TOUCH % bits)) & 1UL);
  }
  minX_ = best.ax.minimum;
  maxX_ = best.ax.maximum;
  minY_ = best.ay.minimum;
  maxY_ = best.ay.maximum;
  const std::string found = best.path + " (" + best.name + ")";
  if (ioctl(touchFd_, EVIOCGRAB, 1) != 0) {
    std::fprintf(stderr, "warning: could not grab %s\n", found.c_str());
  }
  std::fprintf(stderr, "touch: %s %s, x %d..%d y %d..%d -> screen %dx%d (swap %d, mirror x %d y %d)\n",
               found.c_str(), best.mt ? (best.slots ? "multi-touch" : "multi-touch without slots") : "single-point",
               minX_, maxX_, minY_, maxY_, screenW_, screenH_, swap_, mirrorX_, mirrorY_);
  return true;
}

void KindleInput::watchPower() {
  powerFd_[0] = watchPowerEvent("goingToScreenSaver", &powerPid_[0]);
  powerFd_[1] = watchPowerEvent("outOfScreenSaver", &powerPid_[1]);
  powerFd_[2] = watchPowerEvent("*", &powerPid_[2]);
}

static int scaleTo(int raw, int min, int max, int size) {
  if (max <= min) return raw;
  long v = static_cast<long>(raw - min) * (size - 1) / (max - min);
  if (v < 0) v = 0;
  if (v >= size) v = size - 1;
  return static_cast<int>(v);
}

// Raw panel coordinates -> screen pixels. Swap first (scaling each raw axis by its own range),
// then mirror, as FBInk describes.
void KindleInput::mapPoint(int rawX, int rawY, int& x, int& y) const {
  if (swap_) {
    x = scaleTo(rawY, minY_, maxY_, screenW_);
    y = scaleTo(rawX, minX_, maxX_, screenH_);
  } else {
    x = scaleTo(rawX, minX_, maxX_, screenW_);
    y = scaleTo(rawY, minY_, maxY_, screenH_);
  }
  if (mirrorX_) x = screenW_ - 1 - x;
  if (mirrorY_) y = screenH_ - 1 - y;
  if (rotation_) {  // reading turned sideways or upside down: into the rotated picture's coordinates
    const int px = x, py = y;
    panelToLogical(rotation_, screenW_, screenH_, px, py, x, y);
  }
}

// One frame of fingers (from TouchDecoder) -> the gesture classifier.
void KindleInput::handleFrame(const TouchFrame& f, GestureClassifier& gestures) {
  const int fingers = f.fingers;
  // --- Two fingers: a pinch/spread. The one-finger gesture is cancelled on pinchBegin, so a
  // pinch can't also turn a page. ---
  if (fingers == 2) {
    int x0, y0, x1, y1;
    mapPoint(f.rawX[0], f.rawY[0], x0, y0);
    mapPoint(f.rawX[1], f.rawY[1], x1, y1);
    const int dx = x1 - x0, dy = y1 - y0;
    const int sep = static_cast<int>(std::lround(std::sqrt(static_cast<double>(dx * dx + dy * dy))));
    if (!gestures.pinchActive()) gestures.pinchBegin(sep);
    else gestures.pinchUpdate(sep);
    wasContact_ = true;
    return;
  }
  if (gestures.pinchActive()) gestures.pinchEnd();

  // --- One finger (or none): the usual taps and swipes. ---
  if (fingers == 1) {
    int x, y;
    mapPoint(f.rawX[0], f.rawY[0], x, y);
    if (!wasContact_) gestures.down(nowMs(), x, y);
    else gestures.move(x, y);
  } else if (fingers == 0 && wasContact_) {
    gestures.up(nowMs());
  }
  wasContact_ = fingers >= 1;
}

// After the kernel's buffer overflowed: what is on the panel right now, straight from the kernel.
TouchState KindleInput::queryTouchState() const {
  TouchState st;
  unsigned long keys[KEY_MAX / (8 * sizeof(unsigned long)) + 1] = {};
  // Only a panel that has BTN_TOUCH can say "nothing down" with it (otherwise the bit is always 0).
  if (hasBtnTouch_ && ioctl(touchFd_, EVIOCGKEY(sizeof(keys)), keys) >= 0) {
    const size_t bits = 8 * sizeof(unsigned long);
    st.touchKnown = true;
    st.touchDown = (keys[BTN_TOUCH / bits] >> (BTN_TOUCH % bits)) & 1UL;
  }
  if (mt_ && slots_ > 0) {
    input_absinfo slot{};
    if (ioctl(touchFd_, EVIOCGABS(ABS_MT_SLOT), &slot) == 0) {
      // EVIOCGMTSLOTS fills one value per slot after the event code.
      std::vector<int32_t> ids(1 + static_cast<size_t>(slots_)), xs(ids.size()), ys(ids.size());
      ids[0] = ABS_MT_TRACKING_ID;
      xs[0] = ABS_MT_POSITION_X;
      ys[0] = ABS_MT_POSITION_Y;
      const size_t bytes = ids.size() * sizeof(int32_t);
      if (ioctl(touchFd_, EVIOCGMTSLOTS(bytes), ids.data()) >= 0 && ioctl(touchFd_, EVIOCGMTSLOTS(bytes), xs.data()) >= 0 &&
          ioctl(touchFd_, EVIOCGMTSLOTS(bytes), ys.data()) >= 0) {
        st.slotsKnown = true;
        st.slot = slot.value;
        for (int i = 0; i < kMaxTouchSlots && i < slots_; ++i) {
          st.id[i] = ids[1 + i];
          st.x[i] = xs[1 + i];
          st.y[i] = ys[1 + i];
        }
      }
    }
  } else if (!mt_) {
    input_absinfo ax{}, ay{};
    if (ioctl(touchFd_, EVIOCGABS(ABS_X), &ax) == 0 && ioctl(touchFd_, EVIOCGABS(ABS_Y), &ay) == 0) {
      st.pointKnown = true;
      st.px = ax.value;
      st.py = ay.value;
    }
  }
  return st;
}

void KindleInput::readTouch(GestureClassifier& gestures) {
  input_event ev[64];
  for (;;) {
    const ssize_t n = read(touchFd_, ev, sizeof(ev));
    if (n <= 0) return;
    for (size_t i = 0; i < static_cast<size_t>(n) / sizeof(input_event); ++i) {
      const input_event& e = ev[i];
      // The decoder (touch_decoder.h) knows each kind of Kindle panel; it hands back a frame of
      // fingers at every SYN_REPORT.
      TouchFrame f;
      if (decoder_.feed(e.type, e.code, e.value, &f)) {
        handleFrame(f, gestures);
      } else if (decoder_.resyncDue()) {
        // Everything still queued is older than the state about to be read: drop it (the rest of
        // this batch, and whatever the kernel holds), then read the panel's state.
        std::fprintf(stderr, "touch: events were dropped, reading the panel's state again\n");
        while (read(touchFd_, ev, sizeof(ev)) > 0) {
        }
        handleFrame(decoder_.resync(queryTouchState()), gestures);
        return;
      }
    }
  }
}

// What a power-service line means, by name (lines look like "goingToScreenSaver 2").
// On the Paperwhite 2024 with a passcode set, waking sends goingToPasswdDlg (the Kindle heads for its
// own password screen, which can't show while the app runs) — never outOfScreenSaver. Seen in the
// device log. wakeupFromSuspend / readyToSuspend are the Kindle's own housekeeping (it wakes briefly on
// timers while still asleep), so they are *not* wakes.
static PowerEvent powerEventIn(const std::string& line) {
  if (line.find("goingToScreenSaver") != std::string::npos) return PowerEvent::Sleep;
  if (line.find("outOfScreenSaver") != std::string::npos || line.find("goingToPasswdDlg") != std::string::npos) {
    return PowerEvent::Wake;
  }
  return PowerEvent::None;
}

PowerEvent KindleInput::pump(GestureClassifier& gestures, int timeoutMs) {
  pollfd fds[1 + kPowerListeners];
  int count = 0;
  if (touchFd_ >= 0) fds[count++] = pollfd{touchFd_, POLLIN, 0};
  for (int i = 0; i < kPowerListeners; ++i) {
    if (powerFd_[i] >= 0) fds[count++] = pollfd{powerFd_[i], POLLIN, 0};
  }
  if (poll(fds, count, timeoutMs) <= 0) return PowerEvent::None;
  PowerEvent event = PowerEvent::None;
  for (int i = 0; i < count; ++i) {
    if (!(fds[i].revents & (POLLIN | POLLHUP))) continue;
    if (fds[i].fd == touchFd_) {
      readTouch(gestures);
      continue;
    }
    for (int k = 0; k < kPowerListeners; ++k) {
      if (fds[i].fd != powerFd_[k]) continue;
      char buf[512];
      const ssize_t n = read(powerFd_[k], buf, sizeof(buf) - 1);
      if (n <= 0) {  // the listener stopped (or '*' isn't supported): log it once and forget it
        std::fprintf(stderr, "power: listener %d stopped\n", k);
        close(powerFd_[k]);
        powerFd_[k] = -1;
        continue;
      }
      buf[n] = 0;
      std::string all(buf);
      size_t start = 0;
      while (start < all.size()) {
        size_t end = all.find('\n', start);
        if (end == std::string::npos) end = all.size();
        const std::string line = all.substr(start, end - start);
        start = end + 1;
        if (line.empty()) continue;
        // Log everything the '*' listener hears (except the frequent battery chatter), so we learn
        // what this firmware sends; the named listeners only log what they act on.
        const PowerEvent e = powerEventIn(line);
        if (k == 2 && line.find("batt") == std::string::npos) std::fprintf(stderr, "power event: %s\n", line.c_str());
        else if (k != 2 && e != PowerEvent::None) std::fprintf(stderr, "power: %s\n", line.c_str());
        if (e != PowerEvent::None) event = e;
      }
    }
  }
  return event;
}

}  // namespace cindro3
