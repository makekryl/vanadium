add_library(vanadium_lint STATIC
  src/Linter.cpp
  src/Problem.cpp

  src/rules/NoEmpty.cpp
  src/rules/NoTransitiveImports.cpp
  src/rules/NoUnnecessaryValueof.cpp
  src/rules/NoUnusedImports.cpp
  src/rules/NoUnusedVars.cpp
  src/rules/PreferConst.cpp
)

target_include_directories(vanadium_lint PUBLIC
  include
)

target_link_libraries(vanadium_lint PUBLIC
  vanadium_lib_common
  vanadium_core
)

add_gtest_executable(vanadium_lint)
