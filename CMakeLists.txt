cmake_minimum_required(VERSION 3.20)
project(ThemeFlip VERSION 1.0.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(CTest)
if(BUILD_TESTING)
  add_executable(ThemeDecisionTests tests/test_decision.cpp)
  target_include_directories(ThemeDecisionTests PRIVATE include)
  add_test(NAME ThemeDecisionTests COMMAND ThemeDecisionTests)
  add_executable(SkyTransitionTests tests/test_transition.cpp)
  target_include_directories(SkyTransitionTests PRIVATE src)
  add_test(NAME SkyTransitionTests COMMAND SkyTransitionTests)
endif()

if(WIN32)
  # A native static C runtime avoids distributing separate VC++ runtime files.
  if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
  endif()
  add_compile_definitions(UNICODE _UNICODE)
  enable_language(RC)
  add_library(ThemeWindows STATIC src/ThemeWindows.cpp)
  target_include_directories(ThemeWindows PUBLIC include)
  target_link_libraries(ThemeWindows PUBLIC advapi32 ktmw32 user32)

  if(BUILD_TESTING)
    add_executable(ThemeRegistryTests tests/test_registry.cpp src/ThemeWindows.cpp)
    target_include_directories(ThemeRegistryTests PRIVATE include)
    target_compile_definitions(ThemeRegistryTests PRIVATE THEMEFLIP_REGISTRY_TEST)
    target_link_libraries(ThemeRegistryTests PRIVATE advapi32 ktmw32 user32)
    add_test(NAME ThemeRegistryTests COMMAND ThemeRegistryTests)
  endif()

  add_executable(ThemeFlip WIN32 src/PanelMain.cpp src/PanelDrawing.cpp assets/themeflip.rc)
  target_link_libraries(ThemeFlip PRIVATE ThemeWindows gdiplus dwmapi gdi32 comctl32)
  add_executable(ThemeFlipToggle WIN32 src/ToggleMain.cpp assets/themeflip.rc)
  target_link_libraries(ThemeFlipToggle PRIVATE ThemeWindows)

  foreach(app ThemeFlip ThemeFlipToggle)
    target_compile_definitions(${app} PRIVATE
      THEMEFLIP_VERSION="${PROJECT_VERSION}"
      THEMEFLIP_VERSION_NUM=${PROJECT_VERSION_MAJOR},${PROJECT_VERSION_MINOR},${PROJECT_VERSION_PATCH},0)
  endforeach()

  if(MSVC)
    target_compile_options(ThemeWindows PRIVATE /W4 /utf-8)
    target_compile_options(ThemeFlip PRIVATE /W4 /utf-8)
    target_compile_options(ThemeFlipToggle PRIVATE /W4 /utf-8)
    # The .rc includes our own requested-execution-level / DPI manifest.
    target_link_options(ThemeFlip PRIVATE /MANIFEST:NO)
    target_link_options(ThemeFlipToggle PRIVATE /MANIFEST:NO)
  endif()
endif()
