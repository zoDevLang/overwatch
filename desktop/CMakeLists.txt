cmake_minimum_required(VERSION 3.21)
project(overwatch_desktop VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(OVERWATCH_BUILD_GUI "Build the Qt dashboard" ON)

if(NOT ANDROID)
  enable_testing()
  add_executable(device_test tests/device_test.cpp)
  target_include_directories(device_test PRIVATE domain)
  add_test(NAME domain COMMAND device_test)
endif()

if(OVERWATCH_BUILD_GUI)
  find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Network Qml Quick QuickControls2)
  qt_standard_project_setup(REQUIRES 6.5)

  qt_add_executable(overwatch src/main.cpp src/controller.hpp src/controller.cpp)
  target_include_directories(overwatch PRIVATE domain src)

  set(QML_FILES Main DeviceCard ProfilePage ConnectPage)
  set(QML_PATHS)
  foreach(name IN LISTS QML_FILES)
    set_source_files_properties(qml/${name}.qml PROPERTIES QT_RESOURCE_ALIAS ${name}.qml)
    list(APPEND QML_PATHS qml/${name}.qml)
  endforeach()
  qt_add_qml_module(overwatch URI Overwatch VERSION 1.0 QML_FILES ${QML_PATHS})

  target_link_libraries(overwatch PRIVATE Qt6::Core Qt6::Gui Qt6::Network Qt6::Qml Qt6::Quick Qt6::QuickControls2)
  set_target_properties(overwatch PROPERTIES WIN32_EXECUTABLE ON MACOSX_BUNDLE ON
    QT_ANDROID_PACKAGE_NAME org.overwatch.dashboard)

  if(ANDROID)
    # Qt on Android needs OpenSSL libraries bundled for HTTPS.
    include(FetchContent)
    FetchContent_Declare(android_openssl DOWNLOAD_EXTRACT_TIMESTAMP true
      URL https://github.com/KDAB/android_openssl/archive/refs/heads/master.zip)
    FetchContent_MakeAvailable(android_openssl)
    include(${android_openssl_SOURCE_DIR}/android_openssl.cmake)
    add_android_openssl_libraries(overwatch)
  endif()
endif()
