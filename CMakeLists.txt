cmake_minimum_required(VERSION 3.30)

include(FetchContent)

project(aitrack)

FetchContent_Declare(
    onnxruntime
    URL https://github.com/microsoft/onnxruntime/releases/download/v1.4.0/onnxruntime-linux-x64-1.4.0.tgz
)

FetchContent_MakeAvailable(onnxruntime)

# Set C++ standard
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOMOC ON)

# Find required packages
find_package(Qt5 REQUIRED COMPONENTS Core Widgets Gui Network X11Extras)

find_package(OpenCV REQUIRED)
find_package(spdlog REQUIRED)
find_package(PkgConfig REQUIRED)

# X11 libraries (required for QGlobalShortcut)
find_package(X11 REQUIRED)

# Optional packages (use pkg-config for less common libraries)
pkg_check_modules(XCB xcb)
pkg_check_modules(X11_XCB x11-xcb)
pkg_check_modules(XSETTINGS libxsettings-client)

# Include directories
include_directories(
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${onnxruntime_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/AITracker/src
    ${CMAKE_CURRENT_SOURCE_DIR}/Client/src
    ${CMAKE_CURRENT_SOURCE_DIR}/Client/Include
)

# Source files
set(SOURCES
    AITracker/src/data.cpp
    AITracker/src/filters.cpp
    AITracker/src/imageprocessor.cpp
    AITracker/src/model.cpp
    AITracker/src/PositionSolver.cpp
    Client/src/Main.cpp
    Client/src/camera/CameraFactory.cpp
    Client/src/camera/CameraSettings.cpp
    Client/src/camera/OCVCamera.cpp
    Client/src/model/Config.cpp
    Client/src/model/UDPSender.cpp
    Client/src/model/UpdateChecker.cpp
    Client/src/presenter/presenter.cpp
    Client/src/tracker/TrackerFactory.cpp
    Client/src/tracker/TrackerWrapper.cpp
    Client/src/view/ConfigWindow.cpp
    Client/src/view/WindowMain.cpp
    Client/src/view/HeadCalibrationWindow.cpp
    Client/src/utils/qglobalshortcuts/qglobalshortcut.cc
    Client/src/utils/qglobalshortcuts/qglobalshortcut_x11.cc
)

# Header files
set(HEADERS
    Client/resource.h
    AITracker/src/data.h
    AITracker/src/filters.h
    AITracker/src/imageprocessor.h
    AITracker/src/model.h
    AITracker/src/PositionSolver.h
    Client/src/version.h
    Client/src/camera/Camera.h
    Client/src/camera/CameraFactory.h
    Client/src/camera/CameraSettings.h
    Client/src/camera/NullCamera.h
    Client/src/camera/OCVCamera.h
    Client/src/model/Config.h
    Client/src/model/UDPSender.h
    Client/src/model/UpdateChecker.h
    Client/src/presenter/i_presenter.h
    Client/src/presenter/presenter.h
    Client/src/tracker/ITrackerWrapper.h
    Client/src/tracker/TrackerFactory.h
    Client/src/tracker/TrackerWrapper.h
    Client/src/view/ConfigWindow.h
    Client/src/view/HeadCalibrationWindow.h
    Client/src/view/i_view.h
    Client/src/view/WindowMain.h
    Client/src/utils/qglobalshortcuts/qglobalshortcut.h
)

# UI files
set(UI_FILES
    Client/src/view/ConfigWindow.ui
    Client/src/view/MainWindow.ui
    Client/src/view/HeadCalibrationWindow.ui
)

# Resource files
set(RESOURCE_FILES
    Client/res/Resource.qrc
    Client/src/view/Resource.qrc
)

# Create executable
add_executable(${PROJECT_NAME}
    ${SOURCES}
    ${HEADERS}
    ${UI_FILES}
    ${RESOURCE_FILES}
)

# Link libraries
target_link_libraries(${PROJECT_NAME}
    Qt5::Core
    Qt5::Widgets
    Qt5::Gui
    Qt5::Network
    Qt5::X11Extras
    opencv_core
    opencv_imgproc
    opencv_imgcodecs
    opencv_videoio
    opencv_highgui
    opencv_dnn
    opencv_objdetect
    spdlog::spdlog
    ${X11_LIBRARIES}
)

# ONNXRuntime library
target_link_directories(${PROJECT_NAME} PRIVATE
    ${onnxruntime_SOURCE_DIR}/lib
)

target_link_libraries(${PROJECT_NAME} onnxruntime)

# OpenMP
find_package(OpenMP REQUIRED)
if(OpenMP_CXX_FOUND)
    target_link_libraries(${PROJECT_NAME} OpenMP::OpenMP_CXX)
endif()

# Optional libraries
if(XCB_FOUND)
    target_link_libraries(${PROJECT_NAME} ${XCB_LIBRARIES})
    target_compile_options(${PROJECT_NAME} PRIVATE ${XCB_CFLAGS_OTHER})
endif()

if(X11_XCB_FOUND)
    target_link_libraries(${PROJECT_NAME} ${X11_XCB_LIBRARIES})
    target_compile_options(${PROJECT_NAME} PRIVATE ${X11_XCB_CFLAGS_OTHER})
endif()

if(XSETTINGS_FOUND)
    target_link_libraries(${PROJECT_NAME} ${XSETTINGS_LIBRARIES})
    target_compile_options(${PROJECT_NAME} PRIVATE ${XSETTINGS_CFLAGS_OTHER})
endif()

# Set rpath for runtime library loading
set_target_properties(${PROJECT_NAME} PROPERTIES
    INSTALL_RPATH "$ORIGIN/../share/aitrack/lib"
    BUILD_RPATH "${onnxruntime_SOURCE_DIR}/lib"
    BUILD_WITH_INSTALL_RPATH FALSE
)
