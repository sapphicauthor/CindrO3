// Tests PIN Lock's logic (src/pin_lock.h): SHA-256 against the standard's examples, salted hashes,
// and AvesO3's steps (current PIN, new PIN, confirm; a wrong entry clears and says so).
#include "pin_lock.h"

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

using namespace cindro3;
using R = PinEntry::Result;

static R type(PinEntry& e, const char* pin, const std::string& salt, const std::string& hash, std::string* s = nullptr,
              std::string* h = nullptr) {
  R r = R::Typing;
  for (const char* p = pin; *p; ++p) r = e.press(*p, salt, hash, s, h);
  return r;
}

int main() {
  CHECK(toHex(sha256("")) == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
  CHECK(toHex(sha256("abc")) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
  CHECK(toHex(sha256("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq")) ==
        "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
  CHECK(toHex(sha256(std::string(1000, 'a'))) == "41edece42d63e8d9bf515a9ba6932e1c20cbc9f5a5d134645adb5db1b9737ea3");

  const std::string s1 = newPinSalt(), s2 = newPinSalt();
  CHECK(s1.size() == 32 && s1 != s2);
  const std::string h = hashPin(s1, "1234");
  CHECK(h.size() == 64 && h != toHex(sha256("1234")));  // salted: not the PIN's plain hash (hex can contain "1234" by chance)
  CHECK(hashPin(s2, "1234") != h);  // a different salt, a different hash
  CHECK(pinMatches(s1, h, "1234") && !pinMatches(s1, h, "1235") && !pinMatches(s1, "", "1234"));

  // Setting a first PIN: new, then confirm.
  PinEntry e;
  std::string salt, hash;
  e.start(PinEntry::Mode::Setup, false);
  CHECK(std::string(e.message) == "Set a 4-Digit PIN");
  CHECK(type(e, "246", "", "") == R::Typing && e.digits == "246");
  e.backspace();
  CHECK(e.digits == "24");
  CHECK(type(e, "68", "", "") == R::Typing && std::string(e.message) == "Confirm PIN" && e.digits.empty());
  CHECK(type(e, "1111", "", "") == R::Typing && e.wrong && std::string(e.message) == "PINs Didn't Match");
  CHECK(type(e, "2468", "", "") == R::Typing);
  CHECK(type(e, "2468", "", "", &salt, &hash) == R::Saved && pinMatches(salt, hash, "2468"));

  // Unlocking: wrong clears and says so; right opens.
  e.start(PinEntry::Mode::Unlock, true);
  CHECK(type(e, "0000", salt, hash) == R::Typing && e.wrong && std::string(e.message) == "Incorrect PIN");
  CHECK(e.digits.empty());
  CHECK(type(e, "2468", salt, hash) == R::Unlocked);
  CHECK(e.press('5', salt, hash, nullptr, nullptr) == R::Typing);  // only digits; never more than four
  CHECK(e.press('x', salt, hash, nullptr, nullptr) == R::Typing && e.digits == "5");

  // Changing it: the current one first.
  e.start(PinEntry::Mode::Setup, true);
  CHECK(std::string(e.message) == "Enter PIN");
  CHECK(type(e, "1357", salt, hash) == R::Typing && e.wrong && e.stage == PinEntry::Stage::Current);
  CHECK(type(e, "2468", salt, hash) == R::Typing && e.stage == PinEntry::Stage::New);
  std::string salt2, hash2;
  type(e, "9753", salt, hash);
  CHECK(type(e, "9753", salt, hash, &salt2, &hash2) == R::Saved && pinMatches(salt2, hash2, "9753"));

  // Turning PIN Lock on or off: the current PIN.
  e.start(PinEntry::Mode::Verify, true);
  CHECK(type(e, "9753", salt2, hash2) == R::Verified);

  if (failures) return 1;
  std::printf("pin lock: SHA-256, salted hashes, and setting, changing and entering a PIN\n");
  return 0;
}
