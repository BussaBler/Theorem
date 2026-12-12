cmake_minimum_required(VERSION 3.20)

option(AX_SHIPPING "Build a distributable version of Theorem (app bundle on macOS, self-contained folder on Windows/Linux)" OFF)

if (AX_SHIPPING AND CMAKE_HOST_SYSTEM_NAME STREQUAL "Darwin")
  set(THEOREM_MIN_MACOS "26.0")
  if (NOT CMAKE_OSX_DEPLOYMENT_TARGET OR CMAKE_OSX_DEPLOYMENT_TARGET VERSION_LESS THEOREM_MIN_MACOS)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "${THEOREM_MIN_MACOS}" CACHE STRING "Minimum macOS version for shipping builds" FORCE)
  endif()
  set(CMAKE_OSX_ARCHITECTURES "arm64" CACHE STRING "Target architectures" FORCE)
endif()

project(Theorem VERSION 1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_COLOR_DIAGNOSTICS ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/Bin/Runtime)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/Bin/Shared)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/Bin/Static)

add_subdirectory(Engine/Axiom)

file(GLOB_RECURSE THEOREM_SOURCES "Source/*.cpp")
file(GLOB_RECURSE THEOREM_HEADERS "Source/*.h")

add_executable(Theorem ${THEOREM_SOURCES} ${THEOREM_HEADERS})
target_link_libraries(Theorem PRIVATE AxiomEngine)
target_include_directories(Theorem PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/Source)

target_compile_definitions(Theorem PRIVATE
  $<$<CONFIG:Debug>:TH_DEBUG>
  $<$<CONFIG:Release>:TH_RELEASE>
)

if (MSVC)
  target_compile_options(Theorem PRIVATE /nologo /FS /permissive-)
  target_link_options(Theorem PRIVATE /nologo)
else()
  target_compile_options(Theorem PRIVATE -pedantic -Wno-invalid-offsetof)
  if (AX_SHIPPING)
    if (APPLE)
      target_compile_options(Theorem PRIVATE -mcpu=apple-m1)
    endif()
  else()
    target_compile_options(Theorem PRIVATE $<$<CONFIG:Release>:-march=native>)
  endif()
  if (CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    target_compile_options(Theorem PRIVATE -fexperimental-library)
  endif()
endif()

if (AX_SHIPPING)
  set(THEOREM_ENGINE_PACKAGES "${CMAKE_CURRENT_SOURCE_DIR}/Engine/Axiom/Packages")

  if (APPLE)
    set_target_properties(Theorem PROPERTIES
      MACOSX_BUNDLE TRUE
      MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/Resources/macOS/Info.plist.in"
      MACOSX_BUNDLE_BUNDLE_NAME "Theorem"
      MACOSX_BUNDLE_EXECUTABLE_NAME "Theorem"
      MACOSX_BUNDLE_GUI_IDENTIFIER "com.bussabler.theorem"
      MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
      MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
    )
    set(THEOREM_RESOURCE_DIR "$<TARGET_BUNDLE_CONTENT_DIR:Theorem>/Resources/Axiom")
  else()
    set(THEOREM_RESOURCE_DIR "$<TARGET_FILE_DIR:Theorem>/Axiom")
    if (MSVC)
      target_link_options(Theorem PRIVATE /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup)
    endif()
  endif()

  add_custom_command(TARGET Theorem POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E rm -rf "${THEOREM_RESOURCE_DIR}"
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${THEOREM_ENGINE_PACKAGES}" "${THEOREM_RESOURCE_DIR}/Packages"
    COMMENT "Copying engine packages into the distributable"
    VERBATIM
  )

  if (APPLE)
    add_custom_command(TARGET Theorem POST_BUILD
      COMMAND codesign --force --deep --sign - "$<TARGET_BUNDLE_DIR:Theorem>"
      COMMENT "Ad-hoc signing Theorem.app"
      VERBATIM
    )
  endif()
endif()
