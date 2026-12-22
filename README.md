# `rime-leveldb-lock-redirect`

`plugins/leveldb-lock-redirect` 是面向 `librime` 的跨平台 LevelDB 锁文件重定向插件。

## C / C++ 接口

包含 [src/leveldb_lock_redirect.h](src/leveldb_lock_redirect.h)：

```c
/* 启用重定向（建议在 RimeInitialize / RimeCreateSession 之前调用） */
rime_set_leveldb_lock_dir("/path/to/private/LevelDBLocks");

/* 传入 NULL 或空字符串恢复 leveldb::Env::Default() */
rime_set_leveldb_lock_dir(NULL);
```

C++ 亦可直接调用 `hamster::set_leveldb_lock_dir(const char* lock_dir)`，或在动态插件模式下通过 `RimeFindModule("leveldb_lock_redirect")->get_api()` 获取 `RimeLevelDbLockRedirectApi`。

## 构建与测试

置于 `librime/plugins/leveldb-lock-redirect` 后，CMake 会自动发现并编译：

```bash
# 运行插件单元测试
cmake -B build -DBUILD_TEST=ON -DBUILD_LEVELDB_LOCK_REDIRECT_TESTS=ON
cmake --build build --target leveldb_lock_redirect_tests -j
ctest --test-dir build -R leveldb_lock_redirect --output-on-failure
```

> 说明：上游 `libleveldb` 默认使用 `-fno-rtti`（MSVC `/GR-`）编译，不导出 `leveldb::EnvWrapper` 与 `leveldb::FileLock` 的 `typeinfo`。本插件的 `CMakeLists.txt` 对 `src/leveldb_lock_redirect.cc` 单独启用了 `-fno-rtti`（`/GR-`），以兼容所有平台的 `libleveldb` 静态库。
