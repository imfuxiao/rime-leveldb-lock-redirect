cmake_minimum_required(VERSION 3.16)
project(rime-leveldb-lock-redirect LANGUAGES CXX)

option(BUILD_LEVELDB_LOCK_REDIRECT_TESTS
  "Build leveldb-lock-redirect plugin tests" OFF)

# Upstream libleveldb is built with -fno-rtti (/GR-), so any translation unit
# subclassing leveldb::EnvWrapper / leveldb::FileLock must also disable RTTI.
if(MSVC)
  set_source_files_properties(src/leveldb_lock_redirect.cc
    PROPERTIES COMPILE_OPTIONS "/GR-")
else()
  set_source_files_properties(src/leveldb_lock_redirect.cc
    PROPERTIES COMPILE_OPTIONS "-fno-rtti")
endif()

add_library(rime-leveldb-lock-redirect-objs OBJECT
  src/leveldb_lock_redirect.cc
  src/leveldb_lock_redirect_module.cc
)
target_compile_features(rime-leveldb-lock-redirect-objs PRIVATE cxx_std_17)
target_include_directories(rime-leveldb-lock-redirect-objs
  PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
if(NOT WIN32)
  target_compile_options(rime-leveldb-lock-redirect-objs PRIVATE
    -Wall
    -Wextra
    -Wundef
    -Wnon-virtual-dtor
    -Woverloaded-virtual
    -Werror=return-type
    -Werror=implicit-fallthrough
    -Werror=format=2
    -Werror=delete-non-virtual-dtor
  )
endif()
if(WIN32 AND BUILD_SHARED_LIBS AND BUILD_MERGED_PLUGINS)
  target_compile_definitions(rime-leveldb-lock-redirect-objs PRIVATE RIME_EXPORTS)
endif()
if(BUILD_SHARED_LIBS)
  set_target_properties(rime-leveldb-lock-redirect-objs
    PROPERTIES
    POSITION_INDEPENDENT_CODE ON)
endif()

set(lock_redirect_deps ${rime_library} ${LevelDb_LIBRARY})
if(BUILD_SEPARATE_LIBS)
  list(APPEND lock_redirect_deps ${rime_dict_library})
endif()

set(plugin_name rime-leveldb-lock-redirect PARENT_SCOPE)
set(plugin_objs $<TARGET_OBJECTS:rime-leveldb-lock-redirect-objs> PARENT_SCOPE)
set(plugin_deps ${lock_redirect_deps} PARENT_SCOPE)
set(plugin_modules leveldb_lock_redirect PARENT_SCOPE)

if(BUILD_LEVELDB_LOCK_REDIRECT_TESTS)
  if(NOT BUILD_TEST)
    message(FATAL_ERROR
      "BUILD_LEVELDB_LOCK_REDIRECT_TESTS requires BUILD_TEST for GoogleTest")
  endif()
  add_subdirectory(test)
endif()
