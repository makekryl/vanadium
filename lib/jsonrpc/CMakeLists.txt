add_library(vanadium_lib_jsonrpc STATIC
  src/Server.cpp
)

target_include_directories(vanadium_lib_jsonrpc PUBLIC
  include
)

target_link_libraries(vanadium_lib_jsonrpc PUBLIC
  vanadium_lib_common
  glaze::glaze
)

add_gtest_executable(vanadium_lib_jsonrpc)
