cmake_minimum_required(VERSION 3.20)

# /Z7 embedded debug info so objects are self-contained and sccache-able.
# CMP0141 is a 3.25 policy; our floor is 3.20, so opt in explicitly where known.
if(POLICY CMP0141)
  cmake_policy(SET CMP0141 NEW)
endif()

project(ja2)

option(USE_SCCACHE "Cache compiled objects with sccache if installed" ON)
if(USE_SCCACHE)
  find_program(SCCACHE_PROGRAM sccache)
  if(SCCACHE_PROGRAM)
    message(STATUS "Using sccache: ${SCCACHE_PROGRAM}")
    set(CMAKE_C_COMPILER_LAUNCHER   "${SCCACHE_PROGRAM}")
    set(CMAKE_CXX_COMPILER_LAUNCHER "${SCCACHE_PROGRAM}")
  endif()
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(LTO_OPTION "Enable link-time optimization if supported by compiler" OFF)

include(CheckIPOSupported)
check_ipo_supported(RESULT LinkTimeOptimization OUTPUT IpoError LANGUAGES C CXX)
if(LinkTimeOptimization AND LTO_OPTION)
  message(STATUS "Configuring WITH link-time optimization")
  set(CMAKE_INTERPROCEDURAL_OPTIMIZATION TRUE)
else()
  message(STATUS "Configuring WITHOUT link-time optimization ${IpoError}")
endif()

# declares the ADDRESS_SANITIZER option and the _asan genexpr used below
include(cmake/AddressSanitizer.cmake)

if(APPLE)
  # Native arm64 macOS port (see PORTING_MACOS.md). Windows-only pieces are skipped below.
  set(JA2_MACOS ON)
  add_compile_definitions(JA2_MACOS)
  find_package(SDL2 REQUIRED CONFIG)
  find_package(EXPAT REQUIRED)
  # The source tree is MSVC-flavoured C++; these keep Apple clang as lenient as clang-cl is.
  add_compile_options(-fshort-wchar -include "${CMAKE_SOURCE_DIR}/compat/wchar_compat.h"
                      -fms-extensions -fdelayed-template-parsing -fno-omit-frame-pointer
                      -Wno-everything -fno-delete-null-pointer-checks)
  # Line tables in optimised builds too, so the crash handler (sgp/platform_sdl/crash_handler.cpp) can print file:line.
  # They don't change the generated code.
  add_compile_options("$<$<CONFIG:Release,MinSizeRel>:-gline-tables-only>")
else()
# keep frame pointers in both MSVC and clang-cl
add_compile_options(/Oy-)
# ja2_wstringstream / ja2_wostream / ja2_wcout (renamed for the macOS port) are std:: aliases here
add_compile_options("$<$<COMPILE_LANGUAGE:CXX>:/FI${CMAKE_SOURCE_DIR}/compat/ja2_wstream.h>")
endif()

if(CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
  add_compile_options(-fno-delete-null-pointer-checks)
endif()

# The C++ ports of the x86 inline-asm blitters are used everywhere but 32-bit MSVC/clang-cl (see sgp/types.h);
# this forces them there too, e.g. to compare their output with the asm.
option(JA2_PORTABLE_BLITTERS "Use the C++ blitters instead of the x86 inline assembly" OFF)
if(JA2_PORTABLE_BLITTERS)
  add_compile_definitions(JA2_NO_INLINE_ASM)
endif()

# whether we are using MSBuild as a generator
set(usingMsBuild $<STREQUAL:${CMAKE_VS_PLATFORM_NAME},Win32>)

# RakNetLibStatic.lib carries /DEFAULTLIB:LIBCMT and /DEFAULTLIB:libcpmt, so the
# static runtime is forced on us until RakNet too is built from source. Debug
# keeps its /MTd only when asan is off: asan needs the release CRT (see below).
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<AND:$<CONFIG:Debug>,$<NOT:${_asan}>>:Debug>")
# make Debug builds /Z7 instead of /Zi so they can be sccache'd. Only a default:
# the packaged build passes its own, for Release (.github/workflows/build.yml).
if(NOT DEFINED CMAKE_MSVC_DEBUG_INFORMATION_FORMAT)
  set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT
    "$<$<CONFIG:Debug,RelWithDebInfo>:Embedded>")
endif()

add_compile_definitions(CINTERFACE XML_STATIC VFS_STATIC VFS_WITH_SLF VFS_WITH_7ZIP)
if(APPLE)
  include_directories("${CMAKE_SOURCE_DIR}" "${CMAKE_SOURCE_DIR}/compat")
endif()
include_directories(
  "${CMAKE_SOURCE_DIR}/Ja2"
  "${CMAKE_SOURCE_DIR}/ext/VFS/include"
  "${CMAKE_SOURCE_DIR}/ext/libsmacker"
  "${CMAKE_SOURCE_DIR}/ext/lua-5.1.5/src"
  "${CMAKE_SOURCE_DIR}/Utils"
  "${CMAKE_SOURCE_DIR}/TileEngine"
  "${CMAKE_SOURCE_DIR}/TacticalAI"
  "${CMAKE_SOURCE_DIR}/ModularizedTacticalAI/include"
  "${CMAKE_SOURCE_DIR}/Tactical"
  "${CMAKE_SOURCE_DIR}/Strategic"
  "${CMAKE_SOURCE_DIR}/sgp"
  "${CMAKE_SOURCE_DIR}/Ja2/Res"
  "${CMAKE_SOURCE_DIR}/lua"
  "${CMAKE_SOURCE_DIR}/Laptop"
  "${CMAKE_SOURCE_DIR}/Multiplayer"
  "${CMAKE_SOURCE_DIR}/Editor"
  "${CMAKE_SOURCE_DIR}/i18n/include"
)

# external libraries
if(APPLE)
  # bundled zlib 1.2.8 trips over macOS's fdopen macro; use the SDK's zlib, keep the `zlib` target name libpng links to
  find_package(ZLIB REQUIRED)
  add_library(zlib INTERFACE)
  target_link_libraries(zlib INTERFACE ZLIB::ZLIB)
endif()
add_subdirectory("ext/libpng")
if(APPLE)
  target_compile_definitions(libpng PRIVATE PNG_NO_ASSEMBLER_CODE)
endif()
if(NOT APPLE)
  add_subdirectory("ext/zlib")
endif()
add_subdirectory("ext/libsmacker")
add_subdirectory("ext/lua-5.1.5")
add_subdirectory("ext/VFS")
target_link_libraries(bfVFS PRIVATE 7z)

if(APPLE)
  set(_ja2_tests_default OFF)
else()
  set(_ja2_tests_default ON)
endif()
option(JA2_TESTS "Build the unit tests" ${_ja2_tests_default})
if(JA2_TESTS)
  set(INSTALL_GTEST OFF)
  add_subdirectory("ext/googletest")
  enable_testing()
endif()

# turn on asan for everything defined below; 3rd party libs above keep defaults
ja2_asan_instrument_first_party()

# from here on down our own code only: vendored code above keeps default flags
include(cmake/Warnings.cmake)

# Compile-time switches for our own code. These belong to the build system, not
# to a header: a #define buried in the source tree is invisible to anyone reading
# the build files, and cannot be varied per configuration. Nothing below should
# ever be reintroduced as a bare #define.
add_compile_definitions(
  # Laptop briefing room (Jazz). Also needs BRIEFING_ROOM in ja2_options.ini and
  # a briefing-room mod, otherwise the room comes up blank.
  ENABLE_BRIEFINGROOM
  ROBOT_ALWAYS_READY
  # keep Assert() live in configurations that would otherwise compile it out
  FORCE_ASSERTS_ON
  # sgp/random.h: the 32-bit PRNG. Turning this off returns the old generator,
  # which only ever yields 2^15 distinct values -- it breaks big maps and
  # invalidates saves.
  BMP_RANDOM
  # Utils/Timer Control.h
  CALLBACKTIMER

  # Multiplayer (WANNE), formerly Multiplayer/connect.h.
  # Interrupts stay off in COOP: AI interrupts computed on a pure client are
  # still wrong. This also drops the server-side ALT+E "override turn" dialog,
  # which should no longer be needed.
  DISABLE_MP_INTERRUPTS_IN_COOP
  # r5623 workaround for the enemy AI deadlocking on a pure-client interrupt
  INTERRUPT_MP_DEADLOCK_FIX
  ENABLE_MP_FRIENDLY_PLAYERS_SHARE_SAME_FOV
)

# ja2export utility
if(NOT APPLE)
add_subdirectory("export/src")
endif()

if(APPLE)
  set(_vfstree_default OFF)
else()
  set(_vfstree_default ON)
endif()
option(BUILD_VFSTREE "Build vfstree, which lists every file in the VFS and where it came from" ${_vfstree_default})
if(BUILD_VFSTREE)
  add_subdirectory(vfstree)
endif()

# static libraries whose translation units don't rely on Application preprocessor definitions.
add_subdirectory(lua)
if(NOT APPLE)
add_subdirectory(Multiplayer)
add_subdirectory(wine)
endif()

# Rebuild the Bink import library rather than link the one the game ships: that one
# is a 2002 long-format ordinal library, and only link.exe still binds it. lld-link
# takes it without complaint but emits an import descriptor with an empty thunk
# table, so every Bink call reaches a stale address and BinkInitialize faults the
# process during the intro. mingw/GNU ar cannot do this at all, see mingw.cmake
#
# asan builds skip this entirely: they compile no-op Bink stubs into the exe
# (ja2_asan_link_binkw32_stub) so no binkw32.dll is imported at all.
if(NOT APPLE AND NOT ADDRESS_SANITIZER AND NOT binkw32_lib)
  # Only the name shape differs by toolchain: lib.exe prepends the x86 leading
  # underscore to every name in the .def, llvm-lib and llvm-dlltool take the name as
  # written. The checked-in file carries the underscore for the llvm tools, so strip
  # it back off for lib.exe -- get this backwards either way and the Bink symbols
  # come out undefined at link time.
  # The test is on the compiler because it is what CMAKE_AR follows: clang-cl reports
  # COMPILER_ID Clang and brings llvm-lib, cl.exe reports MSVC and brings lib.exe. Do
  # not reach for the MSVC variable or COMPILER_FRONTEND_VARIANT here -- both are set
  # for clang-cl too, and either would strip the underscore for the wrong archiver.
  set(binkw32Def "${CMAKE_SOURCE_DIR}/binkw32.def")
  if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    file(READ "${binkw32Def}" binkw32DefText)
    string(REPLACE "\n_" "\n" binkw32DefText "${binkw32DefText}")
    set(binkw32Def "${CMAKE_BINARY_DIR}/binkw32.msvc.def")
    file(WRITE "${binkw32Def}" "${binkw32DefText}")
  endif()
  execute_process(
    COMMAND "${CMAKE_AR}" /nologo /machine:X86
            "/def:${binkw32Def}" "/out:${CMAKE_BINARY_DIR}/binkw32.lib"
    RESULT_VARIABLE binkw32LibResult)
  if(NOT binkw32LibResult EQUAL 0)
    message(FATAL_ERROR "${CMAKE_AR} failed to build the binkw32 import library")
  endif()
  set(binkw32_lib "${CMAKE_BINARY_DIR}/binkw32.lib")
endif()

if(APPLE)
set(Ja2_Libraries
EXPAT::EXPAT
SDL2::SDL2
bfVFS
Lua
smacker
"-framework CoreFoundation"
)
else()
set(Ja2_Libraries
"${CMAKE_SOURCE_DIR}/libexpatMT.lib"
"winmm.lib"
"ws2_32.lib"
"winhttp.lib"
"dbghelp.lib"
bfVFS
Lua
Multiplayer
smacker
wine
)
endif()
# empty under asan (stubs compiled into the exe instead, see above)
if(binkw32_lib)
  list(APPEND Ja2_Libraries "${binkw32_lib}")
endif()

# static libraries whose translation units rely on Application preprocessor definitions.
set(Ja2_Libs
  Editor
  Ja2
  Laptop
  ModularizedTacticalAI
  sgp
  Strategic
  Tactical
  TacticalAI
  TileEngine
  Utils
)
foreach(lib IN LISTS Ja2_Libs)
  add_subdirectory(${lib})
endforeach()

# language library relies on Application preprocessor definition; compiled once per app
# with all 8 languages built in and selected at runtime (docs/plans/language-design.md).
add_subdirectory(i18n)

# simple function to validate the Application choice
include(cmake/ValidateOptions.cmake)

set(ValidApplications JA2 JA2MAPEDITOR JA2UB JA2UBMAPEDITOR)
ValidateOptions("${ValidApplications}" "Applications" "${Applications}" "ApplicationTargets")


# preprocessor definitions for Debug build, per the legacy MSBuild
# WINDOWED_MODE was keyed off _DEBUG in Ja2/local.h, which an asan Debug build
# does not get: it links the release CRT (see CMAKE_MSVC_RUNTIME_LIBRARY above).
option(DEBUG_TEST_VERSION "Debug builds are also beta/test builds: JA2BETAVERSION, JA2TESTVERSION, DEBUG_ATTACKBUSY, WINDOWED_MODE" ON)
set(debugFlags $<IF:$<AND:$<CONFIG:Debug>,$<BOOL:${DEBUG_TEST_VERSION}>>,JA2BETAVERSION;JA2TESTVERSION;DEBUG_ATTACKBUSY;WINDOWED_MODE,>)

foreach(app IN LISTS ApplicationTargets)
  set(isEditor $<STREQUAL:${app},JA2MAPEDITOR>)
  set(isUb $<STREQUAL:${app},JA2UB>)
  set(isUbEditor $<STREQUAL:${app},JA2UBMAPEDITOR>)
  set(compilationFlags
    $<IF:${isEditor},JA2EDITOR;JA2BETAVERSION,>
    $<IF:${isUb},JA2UB;JA2UBMAPS,>
    $<IF:${isUbEditor},JA2UB;JA2UBMAPS;JA2EDITOR;JA2BETAVERSION,>
  )

  foreach(lib IN LISTS Ja2_Libs)
    # library for an application, e.g. JA2UB_sgp
    set(game_library ${app}_${lib})
    add_library(${game_library})
    target_sources(${game_library} PRIVATE ${${lib}Src})
    target_compile_definitions(${game_library} PRIVATE ${compilationFlags} ${debugFlags})
  endforeach()

  # executable for the application, e.g. JA2.exe
  set(exe ${app})
  if(APPLE)
    # wchar16_libc.c: 2-byte wcslen/wmemcpy/... (libSystem's assume 4-byte wchar_t; libc++'s char_traits<wchar_t> calls them)
    add_executable(${exe} sgp/sgp.cpp Multiplayer/mp_stub.cpp sgp/wchar16_libc.c)
    target_link_libraries(${exe} PRIVATE ${Ja2_Libraries})
    # std::wstring members are explicitly instantiated in sgp/platform_sdl/process.cpp (2-byte wchar_t). Keep those symbols private
    # to the executable: otherwise dyld's weak-symbol coalescing rebinds them to libc++.dylib's 4-byte-wchar_t versions.
    target_link_options(${exe} PRIVATE
      "LINKER:-unexported_symbol,__ZNSt3__112basic_stringIwNS_11char_traitsIwEENS_9allocatorIwEEE*"
      "LINKER:-unexported_symbol,__ZNKSt3__112basic_stringIwNS_11char_traitsIwEENS_9allocatorIwEEE*")
    set_target_properties(${exe} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
  else()
  add_executable(${exe} WIN32
    sgp/sgp.cpp
    Ja2/Res/ja2.rc
  )
  # RakNetLibStatic.lib was built against an older CRT and still calls
  # _vsnprintf, which the UCRT only exports through this compatibility library.
  target_link_libraries(${exe} PRIVATE ${Ja2_Libraries} legacy_stdio_definitions.lib)
  endif()
  target_compile_definitions(${exe} PRIVATE ${compilationFlags} ${debugFlags})

  ja2_asan_link_binkw32_stub(${exe})

  # language library for the application, e.g. JA2MAPEDITOR_i18n — one per app, all 8
  # languages compiled in, selected at runtime by BindLanguageStrings
  set(language_library ${exe}_i18n)
  add_library(${language_library})
  target_sources(${language_library} PRIVATE ${i18nSrc})
  target_compile_definitions(${language_library} PRIVATE ${compilationFlags} ${debugFlags})
  if(NOT APPLE)
  target_compile_options(${language_library} PRIVATE /w14062)
  endif()
  target_link_libraries(${exe} PRIVATE ${language_library})

  # go through all game libraries again and link them to the app executable
  foreach(lib IN LISTS Ja2_Libs)
    target_link_libraries(${exe} PRIVATE ${app}_${lib})
  endforeach()

  # for Utils only
  target_link_libraries(${app}_Utils PRIVATE smacker)

  # for SGP only
  if(APPLE)
    target_link_libraries(${app}_sgp PRIVATE SDL2::SDL2)
    target_include_directories(${app}_sgp PRIVATE "${CMAKE_SOURCE_DIR}/ext/stb")
  else()
    target_link_libraries(${app}_sgp PRIVATE "ddraw.lib" "${PROJECT_SOURCE_DIR}/fmodvc.lib")
  endif()
  target_link_libraries(${app}_sgp PRIVATE libpng)
  target_compile_definitions(${app}_sgp PRIVATE ${compilationFlags} ${debugFlags} NO_ZLIB_COMPRESSION)
endforeach()

if(JA2_TESTS)
  add_subdirectory(tests)
endif()
