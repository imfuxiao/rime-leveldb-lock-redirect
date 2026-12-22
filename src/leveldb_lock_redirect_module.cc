// Copyright RIME Developers. Distributed under the BSD License.

#include <rime/module.h>
#include <rime_api.h>

#include "leveldb_lock_redirect.h"

namespace {

RimeCustomApi* rime_leveldb_lock_redirect_get_api() {
  static RimeLevelDbLockRedirectApi s_api = []() {
    RimeLevelDbLockRedirectApi api{};
    RIME_STRUCT_INIT(RimeLevelDbLockRedirectApi, api);
    api.set_lock_dir = &rime_set_leveldb_lock_dir;
    return api;
  }();
  return reinterpret_cast<RimeCustomApi*>(&s_api);
}

}  // namespace

static void rime_leveldb_lock_redirect_initialize() {}

static void rime_leveldb_lock_redirect_finalize() {}

RIME_REGISTER_CUSTOM_MODULE(leveldb_lock_redirect) {
  module->get_api = &rime_leveldb_lock_redirect_get_api;
}
