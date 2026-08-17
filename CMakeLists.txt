cmake_minimum_required(VERSION 3.20)
project(RestMoment LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(RestMoment WIN32
  src/main.cpp
  src/AppPaths.cpp
  src/AppSettings.cpp
  src/RestEngine.cpp
  src/TrayService.cpp
  src/KeyboardBlocker.cpp
  src/WallpaperCarousel.cpp
  src/ReminderService.cpp
  src/UiWindows.cpp
  src/Uninstall.cpp
  resources/app.rc
)

target_include_directories(RestMoment PRIVATE src)
target_compile_definitions(RestMoment PRIVATE UNICODE _UNICODE NOMINMAX)
target_compile_options(RestMoment PRIVATE /W3 /utf-8)
target_link_options(RestMoment PRIVATE "/MANIFEST:NO")

if(MSVC)
  set_property(TARGET RestMoment PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

target_link_libraries(RestMoment PRIVATE
  user32 gdi32 gdiplus shell32 comctl32 advapi32 ole32 uuid shlwapi shcore comdlg32
)

# Copy Assets next to exe after build
add_custom_command(TARGET RestMoment POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory
    "${CMAKE_SOURCE_DIR}/Assets"
    "$<TARGET_FILE_DIR:RestMoment>/Assets"
)
