/* Copyright RIME Developers. Distributed under the BSD License. */

#ifndef RIME_LEVELDB_LOCK_REDIRECT_H_
#define RIME_LEVELDB_LOCK_REDIRECT_H_

#include <rime_api.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Redirects all subsequent rime::LevelDb LOCK files to `lock_dir`.
 * Passing NULL or an empty string restores leveldb::Env::Default().
 * Call before opening any LevelDb instances (e.g. before RimeInitialize /
 * RimeCreateSession).
 */
RIME_DLL void rime_set_leveldb_lock_dir(const char* lock_dir);

typedef struct rime_leveldb_lock_redirect_api_t {
  int data_size;
  void (*set_lock_dir)(const char* lock_dir);
} RimeLevelDbLockRedirectApi;

#ifdef __cplusplus
} /* extern "C" */

namespace hamster {

RIME_DLL void set_leveldb_lock_dir(const char* lock_dir);

} /* namespace hamster */
#endif /* __cplusplus */

#endif /* RIME_LEVELDB_LOCK_REDIRECT_H_ */
