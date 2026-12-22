set(leveldb_lock_redirect_test_impl "")
if(NOT BUILD_MERGED_PLUGINS)
  set(leveldb_lock_redirect_test_impl
    ../src/leveldb_lock_redirect.cc
    ../src/leveldb_lock_redirect_module.cc
  )
  if(MSVC)
    set_source_files_properties(../src/leveldb_lock_redirect.cc
      PROPERTIES COMPILE_OPTIONS "/GR-")
  else()
    set_source_files_properties(../src/leveldb_lock_redirect.cc
      PROPERTIES COMPILE_OPTIONS "-fno-rtti")
  endif()
endif()

add_executable(leveldb_lock_redirect_tests
  leveldb_lock_redirect_test.cc
  ${leveldb_lock_redirect_test_impl}
)
target_compile_features(leveldb_lock_redirect_tests PRIVATE cxx_std_17)
target_include_directories(leveldb_lock_redirect_tests PRIVATE ../src)
if(NOT WIN32)
  target_compile_options(leveldb_lock_redirect_tests PRIVATE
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
  target_compile_definitions(leveldb_lock_redirect_tests PRIVATE RIME_IMPORTS)
endif()

set(leveldb_lock_redirect_test_libs
  GTest::gtest
  ${rime_library}
  ${LevelDb_LIBRARY}
)
if(BUILD_SEPARATE_LIBS)
  list(APPEND leveldb_lock_redirect_test_libs ${rime_dict_library})
endif()
target_link_libraries(leveldb_lock_redirect_tests
  PRIVATE ${leveldb_lock_redirect_test_libs})

add_test(NAME leveldb_lock_redirect.unit COMMAND leveldb_lock_redirect_tests)
