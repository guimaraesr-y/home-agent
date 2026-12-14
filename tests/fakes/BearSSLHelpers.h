#pragma once

namespace BearSSL {
class PublicKey {
 public:
  explicit PublicKey(const char*) {}

  bool isRSA() const {
    return true;
  }
};

class HashSHA256 {};

class SigningVerifier {
 public:
  explicit SigningVerifier(PublicKey*) {}
};
}  // namespace BearSSL
