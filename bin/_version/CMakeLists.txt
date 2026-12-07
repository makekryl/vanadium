if(CMAKE_BUILD_TYPE STREQUAL "Release")
  set(VANADIUM_VERSION_REGEN_STAMP
    "${CMAKE_CURRENT_BINARY_DIR}/vanadium_force_version_regen.stamp"
  )

  add_custom_target(vanadium_force_version_regen
    COMMAND "${CMAKE_COMMAND}" -E touch
            "${VANADIUM_VERSION_REGEN_STAMP}"
    BYPRODUCTS "${VANADIUM_VERSION_REGEN_STAMP}"
    VERBATIM
  )

  set(VANADIUM_VERSION_DEPENDS
    "${VANADIUM_VERSION_REGEN_STAMP}"
  )
endif()

set(VANADIUM_BIN_VERSION_OUTPUT src/version.cpp)

add_custom_command(
  OUTPUT ${VANADIUM_BIN_VERSION_OUTPUT}
  COMMAND ${CMAKE_COMMAND}
          -D WDIR=${PROJECT_SOURCE_DIR}
          -D SRC=${CMAKE_CURRENT_SOURCE_DIR}/${VANADIUM_BIN_VERSION_OUTPUT}.in
          -D DST=${CMAKE_CURRENT_BINARY_DIR}/${VANADIUM_BIN_VERSION_OUTPUT}
          -P ${PROJECT_SOURCE_DIR}/cmake/tools/git_version.cmake
  DEPENDS ${VANADIUM_VERSION_DEPENDS}
  VERBATIM
  CODEGEN
  COMMENT "Extracting revision from git"
)

add_library(vanadium_bin_version STATIC
  ${VANADIUM_BIN_VERSION_OUTPUT}
)

target_include_directories(vanadium_bin_version PUBLIC
  include
)
