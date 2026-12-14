#pragma once

#include <LittleFS.h>
#include <string>

uint32_t fakeMillis = 0;

inline uint32_t millis() {
  return fakeMillis;
}

inline void delay(uint32_t amount) {
  fakeMillis += amount;
}

class IPAddress {
 public:
  IPAddress(uint8_t a, uint8_t b, uint8_t c, uint8_t d) : bytes_{a, b, c, d} {}

  uint8_t operator[](size_t index) const {
    return bytes_[index];
  }

 private:
  uint8_t bytes_[4];
};

constexpr int LOW = 0;
constexpr int HEX = 16;
int fakeButton = 1;

inline int digitalRead(int) {
  return fakeButton;
}

class String {
 public:
  explicit String(const char* value) : value_(value) {}

  String(uint32_t value, int) : value_(std::to_string(value)) {}

  const char* c_str() const {
    return value_.c_str();
  }

  String operator+(const String& other) const {
    return String((value_ + other.value_).c_str());
  }

 private:
  std::string value_;
};

struct FakeSerial {
  template <typename T>
  void println(const T&) {}

  void print(const char*) {}
} Serial;
