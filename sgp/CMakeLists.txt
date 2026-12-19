if(APPLE)
set(sgpPlatformSrc
  "${CMAKE_CURRENT_SOURCE_DIR}/platform_sdl/clipboard.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/platform_sdl/crash_handler.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/platform_sdl/files.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/platform_sdl/input.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/platform_sdl/memory.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/platform_sdl/process.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/platform_sdl/threads_timers.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/platform_sdl/window.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/fmod_sdl.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/ddraw_sdl.cpp" "${CMAKE_SOURCE_DIR}/ext/stb/stb_vorbis.c")
set_source_files_properties("${CMAKE_SOURCE_DIR}/ext/stb/stb_vorbis.c" PROPERTIES COMPILE_OPTIONS "-w")
set(sgpWinFontSrc "${CMAKE_CURRENT_SOURCE_DIR}/WinFont stub.cpp")
else()
set(sgpWinFontSrc "${CMAKE_CURRENT_SOURCE_DIR}/WinFont.cpp")
endif()
set(sgpSrc
"${CMAKE_CURRENT_SOURCE_DIR}/BufferMan.cpp"
"${CMAKE_CURRENT_SOURCE_DIR}/Button Sound Control.cpp"
"${CMAKE_CURRENT_SOURCE_DIR}/Button System.cpp"
"${CMAKE_CURRENT_SOURCE_DIR}/Compression.cpp"
"${CMAKE_CURRENT_SOURCE_DIR}/crash_telemetry.cpp"
"${CMAKE_CURRENT_SOURCE_DIR}/Cursor Control.cpp"
"${CMAKE_CURRENT_SOURCE_DIR}/DEBUG.cpp"
"${CMAKE_CURRENT_SOURCE_DIR}/crash_report.cpp"
"${CMAKE_CURRENT_SOURCE_DIR}/DirectDraw Calls.cpp"
"${CMAKE_CURRENT_SOURCE_DIR}/DirectX Common.cpp"
"${CMAKE_CURRENT_SOURCE_DIR}/English.cpp"
"${CMAKE_CURRENT_SOURCE_DIR}/FileMan.cpp"
"${CMAKE_CURRENT_SOURCE_DIR}/Font.cpp"
"${CMAKE_CURRENT_SOURCE_DIR}/himage.cpp"
"${CMAKE_CURRENT_SOURCE_DIR}/impTGA.cpp"
"${CMAKE_CURRENT_SOURCE_DIR}/input.cpp"
"${CMAKE_CURRENT_SOURCE_DIR}/line.cpp"
"${CMAKE_CURRENT_SOURCE_DIR}/MemMan.cpp"
"${CMAKE_CURRENT_SOURCE_DIR}/mousesystem.cpp"
"${CMAKE_CURRENT_SOURCE_DIR}/PCX.cpp"
"${CMAKE_CURRENT_SOURCE_DIR}/PngLoader.cpp"
"${CMAKE_CURRENT_SOURCE_DIR}/Random.cpp"
"${CMAKE_CURRENT_SOURCE_DIR}/sgp_logger.cpp"
"${CMAKE_CURRENT_SOURCE_DIR}/shading.cpp"
"${CMAKE_CURRENT_SOURCE_DIR}/soundman.cpp"
"${CMAKE_CURRENT_SOURCE_DIR}/STCI.cpp"
"${CMAKE_CURRENT_SOURCE_DIR}/stringicmp.cpp"
"${CMAKE_CURRENT_SOURCE_DIR}/timer.cpp"
"${CMAKE_CURRENT_SOURCE_DIR}/video.cpp"
"${CMAKE_CURRENT_SOURCE_DIR}/vobject.cpp"
"${CMAKE_CURRENT_SOURCE_DIR}/vobject_blitters.cpp"
"${CMAKE_CURRENT_SOURCE_DIR}/vsurface.cpp"
${sgpWinFontSrc}
${sgpPlatformSrc}
PARENT_SCOPE)
