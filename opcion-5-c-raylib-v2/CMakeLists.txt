cmake_minimum_required(VERSION 3.16)
project(corcho_c C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# ---- raylib (incluida en vendor/, así se compila sin internet) ----
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BUILD_GAMES OFF CACHE BOOL "" FORCE)
set(CUSTOMIZE_BUILD OFF CACHE BOOL "" FORCE)
if(UNIX AND NOT APPLE)
  # En Linux funciona tanto en Wayland como en X11
  set(GLFW_BUILD_WAYLAND ON CACHE BOOL "" FORCE)
  set(GLFW_BUILD_X11 ON CACHE BOOL "" FORCE)
endif()
add_subdirectory(vendor/raylib EXCLUDE_FROM_ALL)

add_executable(corcho-c
  src/main.c
  src/model.c
  src/platform.c
  src/theme.c
  src/text.c
  src/board.c
  src/ui.c
  src/md.c
  src/icons.c
  vendor/cjson/cJSON.c
)
target_include_directories(corcho-c PRIVATE src vendor/cjson)
target_link_libraries(corcho-c PRIVATE raylib)

if(WIN32)
  target_link_libraries(corcho-c PRIVATE comdlg32 shell32 ole32 urlmon)
  # Sin ventana de consola en Windows
  if(MSVC)
    target_link_options(corcho-c PRIVATE /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup)
  else()
    target_link_options(corcho-c PRIVATE -mwindows)
  endif()
else()
  target_link_libraries(corcho-c PRIVATE m pthread)
endif()

if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(corcho-c PRIVATE -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers)
endif()
