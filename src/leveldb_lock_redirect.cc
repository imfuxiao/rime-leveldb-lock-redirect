// Copyright RIME Developers. Distributed under the BSD License.

#include "leveldb_lock_redirect.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <mutex>
#include <string>
#include <unordered_set>
#include <utility>

#include <leveldb/env.h>
#include <rime/dict/level_db.h>

namespace {

namespace fs = std::filesystem;

uint64_t Fnv1a64(const std::string& data, uint64_t seed) {
  uint64_t hash = seed;
  for (unsigned char ch : data) {
    hash ^= static_cast<uint64_t>(ch);
    hash *= 1099511628211ULL;
  }
  return hash;
}

std::string HashPath128Hex(const std::string& canonical) {
  // Two independent 64-bit FNV-1a lanes (forward + reverse with distinct seeds).
  const uint64_t hi = Fnv1a64(canonical, 14695981039346656037ULL);
  std::string reversed(canonical.rbegin(), canonical.rend());
  const uint64_t lo = Fnv1a64(reversed, 1099511628211ULL ^ 0x9e3779b97f4a7c15ULL);
  char buf[33];
  std::snprintf(buf, sizeof(buf), "%016llx%016llx",
                static_cast<unsigned long long>(hi),
                static_cast<unsigned long long>(lo));
  return std::string(buf, 32);
}

std::string SanitizeName(const std::string& name) {
  std::string out;
  out.reserve(std::min<size_t>(name.size(), 48));
  for (unsigned char ch : name) {
    if (out.size() >= 48)
      break;
    if (std::isalnum(ch) || ch == '.' || ch == '_' || ch == '-') {
      out.push_back(static_cast<char>(ch));
    } else {
      out.push_back('_');
    }
  }
  return out.empty() ? "db" : out;
}

fs::path CanonicalizePath(const fs::path& input) {
  std::error_code ec;
  fs::path resolved = fs::weakly_canonical(input, ec);
  if (!ec && !resolved.empty()) {
    return resolved;
  }
  return input.lexically_normal();
}

struct TrackedFileLock : public leveldb::FileLock {
  leveldb::FileLock* inner = nullptr;
  std::string key;

  TrackedFileLock(leveldb::FileLock* in, std::string k)
      : inner(in), key(std::move(k)) {}
};

class RedirectedLockEnv : public leveldb::EnvWrapper {
 public:
  static RedirectedLockEnv& Instance() {
    static RedirectedLockEnv* instance = new RedirectedLockEnv();
    return *instance;
  }

  void SetLockDir(fs::path lock_dir) {
    std::lock_guard<std::mutex> guard(mutex_);
    lock_dir_ = std::move(lock_dir);
  }

  leveldb::Status LockFile(const std::string& fname,
                           leveldb::FileLock** lock) override {
    if (!lock) {
      return leveldb::Status::InvalidArgument("null lock output pointer");
    }
    *lock = nullptr;

    fs::path lock_dir;
    {
      std::lock_guard<std::mutex> guard(mutex_);
      lock_dir = lock_dir_;
    }

    const std::string mapped = MapLockPath(fname, lock_dir);

    {
      std::lock_guard<std::mutex> guard(mutex_);
      if (!active_locks_.insert(mapped).second) {
        return leveldb::Status::IOError("lock " + fname,
                                        "already held by process");
      }
    }

    leveldb::FileLock* inner = nullptr;
    leveldb::Status status = target()->LockFile(mapped, &inner);
    if (!status.ok()) {
      std::lock_guard<std::mutex> guard(mutex_);
      active_locks_.erase(mapped);
      return status;
    }

    *lock = new TrackedFileLock(inner, mapped);
    return status;
  }

  leveldb::Status UnlockFile(leveldb::FileLock* lock) override {
    if (!lock) {
      return leveldb::Status::OK();
    }
    auto* tracked = static_cast<TrackedFileLock*>(lock);
    leveldb::Status status = target()->UnlockFile(tracked->inner);
    {
      std::lock_guard<std::mutex> guard(mutex_);
      active_locks_.erase(tracked->key);
    }
    delete tracked;
    return status;
  }

 private:
  RedirectedLockEnv() : EnvWrapper(leveldb::Env::Default()) {}

  static std::string MapLockPath(const std::string& fname,
                                 const fs::path& lock_dir) {
    fs::path input(fname);
    if (lock_dir.empty()) {
      return CanonicalizePath(input).string();
    }
    fs::path db_dir =
        (input.filename() == "LOCK") ? input.parent_path() : input;
    if (db_dir.empty()) {
      db_dir = ".";
    }
    fs::path canonical_db = CanonicalizePath(db_dir);
    std::error_code ec;
    fs::create_directories(lock_dir, ec);
    const std::string stem = SanitizeName(canonical_db.filename().string());
    const std::string hash = HashPath128Hex(canonical_db.generic_string());
    return (lock_dir / (stem + "_" + hash + ".lock")).string();
  }

  std::mutex mutex_;
  fs::path lock_dir_;
  std::unordered_set<std::string> active_locks_;
};

}  // namespace

extern "C" {

RIME_DLL void rime_set_leveldb_lock_dir(const char* lock_dir) {
  if (!lock_dir || lock_dir[0] == '\0') {
    rime::LevelDb::SetEnv(nullptr);
    RedirectedLockEnv::Instance().SetLockDir({});
    return;
  }
  std::error_code ec;
  fs::path dir(lock_dir);
  fs::create_directories(dir, ec);
  RedirectedLockEnv::Instance().SetLockDir(CanonicalizePath(dir));
  rime::LevelDb::SetEnv(&RedirectedLockEnv::Instance());
}

}  // extern "C"

namespace hamster {

RIME_DLL void set_leveldb_lock_dir(const char* lock_dir) {
  rime_set_leveldb_lock_dir(lock_dir);
}

}  // namespace hamster
