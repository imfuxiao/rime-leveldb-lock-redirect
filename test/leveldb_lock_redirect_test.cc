// Copyright RIME Developers. Distributed under the BSD License.

#include <chrono>
#include <cerrno>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#if defined(__APPLE__)
#include <fcntl.h>
#include <unistd.h>
#endif

#include <gtest/gtest.h>
#include <leveldb/env.h>
#include <rime/dict/level_db.h>
#include <rime/module.h>
#include <rime_api.h>

#include "leveldb_lock_redirect.h"

namespace {

namespace fs = std::filesystem;

class ScopedTempDir {
 public:
  explicit ScopedTempDir(const std::string& tag) {
    const auto stamp =
        std::chrono::steady_clock::now().time_since_epoch().count();
    path_ = fs::temp_directory_path() /
            ("rime_lock_redirect_" + tag + "_" + std::to_string(stamp));
    fs::remove_all(path_);
    fs::create_directories(path_);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    fs::remove_all(path_, ec);
  }

  const fs::path& path() const { return path_; }

 private:
  fs::path path_;
};

class ScopedLockDirReset {
 public:
  ~ScopedLockDirReset() { rime_set_leveldb_lock_dir(nullptr); }
};

std::vector<fs::path> ListLockFiles(const fs::path& dir) {
  std::vector<fs::path> out;
  if (!fs::exists(dir)) {
    return out;
  }
  for (const auto& entry : fs::directory_iterator(dir)) {
    if (entry.path().extension() == ".lock") {
      out.push_back(entry.path());
    }
  }
  return out;
}

#if defined(__APPLE__)
bool IsKernelLocked(const fs::path& file_path) {
  int fd = ::open(file_path.c_str(), O_RDWR | O_EXLOCK | O_NONBLOCK);
  if (fd >= 0) {
    ::close(fd);
    return false;
  }
  return errno == EWOULDBLOCK || errno == EAGAIN;
}
#endif

TEST(LevelDbLockRedirectTest, RedirectsLocksToPrivateDirAndReleasesOnClose) {
  ScopedLockDirReset reset;
  ScopedTempDir root("basic");
  const fs::path db_path = root.path() / "user_data" / "moran_pin.userdb";
  const fs::path lock_dir = root.path() / "private_locks";
  fs::create_directories(db_path.parent_path());

  hamster::set_leveldb_lock_dir(lock_dir.string().c_str());
  ASSERT_NE(rime::LevelDb::GetEnv(), leveldb::Env::Default());

  rime::LevelDb db(db_path, "moran_pin");
  ASSERT_TRUE(db.Open());
  EXPECT_TRUE(db.Update("hello", "world"));

  // Data stays in original dir, LOCK does not.
  EXPECT_TRUE(fs::exists(db_path / "CURRENT"));
  EXPECT_FALSE(fs::exists(db_path / "LOCK"));

  // Redirected lock exists in private lock dir and is actively held.
  const auto locks = ListLockFiles(lock_dir);
  ASSERT_EQ(locks.size(), 1u);
  EXPECT_NE(locks[0].filename().string().find("moran_pin.userdb_"),
            std::string::npos);
#if defined(__APPLE__)
  EXPECT_TRUE(IsKernelLocked(locks[0]));
#endif

  // Same-process duplicate open must be rejected without dropping db1's lock.
  rime::LevelDb duplicate(db_path, "moran_pin");
  EXPECT_FALSE(duplicate.Open());
  std::string value;
  EXPECT_TRUE(db.Fetch("hello", &value));
  EXPECT_EQ(value, "world");
#if defined(__APPLE__)
  EXPECT_TRUE(IsKernelLocked(locks[0]));
#endif

  ASSERT_TRUE(db.Close());
#if defined(__APPLE__)
  EXPECT_FALSE(IsKernelLocked(locks[0]));
#endif

  // Reopen works cleanly and persists data.
  ASSERT_TRUE(db.Open());
  value.clear();
  EXPECT_TRUE(db.Fetch("hello", &value));
  EXPECT_EQ(value, "world");
  ASSERT_TRUE(db.Close());
}

TEST(LevelDbLockRedirectTest, RecoverAndRemoveUseRedirectedLockDir) {
  ScopedLockDirReset reset;
  ScopedTempDir root("recover_remove");
  const fs::path db_path = root.path() / "user_data" / "repair_me.userdb";
  const fs::path lock_dir = root.path() / "private_locks";
  fs::create_directories(db_path.parent_path());

  rime_set_leveldb_lock_dir(lock_dir.string().c_str());

  rime::LevelDb db(db_path, "repair_me");
  ASSERT_TRUE(db.Open());
  ASSERT_TRUE(db.Update("k1", "v1"));
  ASSERT_TRUE(db.Close());

  // Corrupt CURRENT to trigger LevelDb::Recover() -> LockFile + RepairDB + UnlockFile.
  {
    std::ofstream current((db_path / "CURRENT").string(),
                          std::ios::binary | std::ios::trunc);
    current << "MANIFEST-99999999\n";
  }

  ASSERT_TRUE(db.Open());
  std::string value;
  EXPECT_TRUE(db.Fetch("k1", &value));
  EXPECT_EQ(value, "v1");
  EXPECT_FALSE(fs::exists(db_path / "LOCK"));
  ASSERT_TRUE(db.Close());

  // Remove() calls DestroyDB with LevelDb::GetEnv().
  ASSERT_TRUE(db.Remove());
  EXPECT_FALSE(fs::exists(db_path / "LOCK"));
}

TEST(LevelDbLockRedirectTest, NullAndEmptyRestoreDefaultEnv) {
  ScopedLockDirReset reset;
  ScopedTempDir root("restore");
  const fs::path lock_dir = root.path() / "private_locks";
  const fs::path db_path = root.path() / "default_data" / "default.userdb";
  fs::create_directories(db_path.parent_path());

  rime_set_leveldb_lock_dir(lock_dir.string().c_str());
  ASSERT_NE(rime::LevelDb::GetEnv(), leveldb::Env::Default());

  rime_set_leveldb_lock_dir("");
  EXPECT_EQ(rime::LevelDb::GetEnv(), leveldb::Env::Default());

  rime_set_leveldb_lock_dir(lock_dir.string().c_str());
  rime_set_leveldb_lock_dir(nullptr);
  EXPECT_EQ(rime::LevelDb::GetEnv(), leveldb::Env::Default());

  rime::LevelDb db(db_path, "default");
  ASSERT_TRUE(db.Open());
  EXPECT_TRUE(fs::exists(db_path / "LOCK"));
  ASSERT_TRUE(db.Close());
}

TEST(LevelDbLockRedirectTest, CustomModuleExposesApi) {
  RimeModule* module = RimeFindModule("leveldb_lock_redirect");
  ASSERT_NE(module, nullptr);
  ASSERT_NE(module->get_api, nullptr);
  auto* api =
      reinterpret_cast<RimeLevelDbLockRedirectApi*>(module->get_api());
  ASSERT_NE(api, nullptr);
  EXPECT_TRUE(RIME_STRUCT_HAS_MEMBER(*api, api->set_lock_dir));
  EXPECT_EQ(api->set_lock_dir, &rime_set_leveldb_lock_dir);
}

}  // namespace

int main(int argc, char** argv) {
  testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
