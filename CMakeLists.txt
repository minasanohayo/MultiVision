cmake_minimum_required(VERSION 3.16)

project(MultiVision VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# ============================================================
# Qt 配置
# ============================================================
find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS
    Core Gui Widgets SerialPort Multimedia OpenGL OpenGLWidgets
)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS
    Core Gui Widgets SerialPort Multimedia OpenGL OpenGLWidgets
)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

# ============================================================
# OpenCV (硬编码路径，与 .pro 文件一致)
# ============================================================
set(OpenCV_INSTALL_DIR "D:/opencv/opencv-4.10.0/build/Desktop_Qt_6_9_3_MSVC2022_64bit-RelWithDebInfo/install")

set(OpenCV_INCLUDE_DIRS
    "${OpenCV_INSTALL_DIR}/include"
    "${OpenCV_INSTALL_DIR}/include/opencv2"
)

set(OpenCV_LIBS
    "${OpenCV_INSTALL_DIR}/lib/opencv_world4100.lib"
)



# ============================================================
# 编译器标志
# ============================================================
if(MSVC)
    add_compile_options(/wd4100)
    add_compile_options(/utf-8)
elseif(MINGW)
    # MinGW 配置（待完善）
    add_compile_options(-Wno-unused-parameter)
endif()

# 去除 MSVC 默认的 /EHsc，避免与 Qt 的 /EHs 冲突
if(MSVC)
    add_compile_options(/EHs)
endif()

add_definitions(-D__STDC_CONSTANT_MACROS)
# 如需启用 FreeType，取消下一行注释
# add_definitions(-DFREETYPE)

# ============================================================
# Release / RelWithDebInfo 配置
# ============================================================
set(CMAKE_CXX_FLAGS_RELWITHDEBINFO
    ${CMAKE_CXX_FLAGS_RELWITHDEBINFO} /Zi /O2 /Ob1 /D NDEBUG
)
# 默认 RelWithDebInfo
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "Build type" FORCE)
endif()

# ============================================================
# FFmpeg (MSVC)
# ============================================================
if(MSVC)
    set(FFMPEG_DIR "D:/Program Files/Qt/ffmpeg-n6.1-latest-win64-lgpl-shared-6.1" CACHE PATH "FFmpeg installation directory")
    set(FFMPEG_INCLUDE_DIR "${FFMPEG_DIR}/include" CACHE PATH "FFmpeg include directory")
    set(FFMPEG_LIB_DIR "${FFMPEG_DIR}/lib" CACHE PATH "FFmpeg lib directory")

    # 注释掉的 MinGW FFmpeg 路径参考:
    # set(FFMPEG_DIR "D:/Qt/ffmpeg-n6.1-latest-win64-lgpl-shared-6.1")
endif()

# ============================================================
# 源代码
# ============================================================
set(SOURCES
    detectprocess.cpp
    frameprocessorworker.cpp
    glwidget.cpp
    imageprocessor.cpp
    imagewidget.cpp
    imagewidget_2.cpp
    main.cpp
    mainwindow.cpp
    mcv.cpp
    player/avpacketqueue.cpp
    player/decodethread.cpp
    player/demuxthread.cpp
    player/player.cpp
    player/qaudioplayer.cpp
    serialframeparser.cpp
    sudokuwidget.cpp
    xe_qtcvutils.cpp
    xeimage.cpp

    caliper/testCaliper.cpp
    caliper/Caliper.cpp
)

set(HEADERS
    detectprocess.h
    frameprocessorworker.h
    glwidget.h
    imageprocessor.h
    imagewidget.h
    imagewidget_2.h
    mainwindow.h
    mcv.h
    player/avpacketqueue.h
    player/decodethread.h
    player/demuxthread.h
    player/player.h
    player/qaudioplayer.h
    player/queue.h
    player/thread.h
    serialframeparser.h
    sudokuwidget.h
    xe_qtcvutils.h
    xeimage.h

    caliper/Caliper.h
)

set(FORMS
    imagewidget.ui
    imagewidget_2.ui
    mainwindow.ui
    sudokuwidget.ui
)

set(RESOURCES
    res.qrc
)

# ============================================================
# 可执行目标
# ============================================================
qt_add_executable(${PROJECT_NAME} WIN32
    ${SOURCES}
    ${HEADERS}
    ${FORMS}
    ${RESOURCES}
    caliper/testCaliper.h
)

target_include_directories(${PROJECT_NAME} PRIVATE ${OpenCV_INCLUDE_DIRS})

# ============================================================
# 链接库
# ============================================================
target_link_libraries(${PROJECT_NAME} PRIVATE
    Qt${QT_VERSION_MAJOR}::Core
    Qt${QT_VERSION_MAJOR}::Gui
    Qt${QT_VERSION_MAJOR}::Widgets
    Qt${QT_VERSION_MAJOR}::SerialPort
    Qt${QT_VERSION_MAJOR}::Multimedia
    Qt${QT_VERSION_MAJOR}::OpenGL
    Qt${QT_VERSION_MAJOR}::OpenGLWidgets
    ${OpenCV_LIBS}
)

# FFmpeg (MSVC)
if(MSVC)
    target_include_directories(${PROJECT_NAME} PRIVATE "${FFMPEG_INCLUDE_DIR}")
    target_link_directories(${PROJECT_NAME} PRIVATE "${FFMPEG_LIB_DIR}")
    target_link_libraries(${PROJECT_NAME} PRIVATE
        avcodec
        avformat
        avfilter
        avutil
        swresample
        swscale
    )
endif()

# MinGW FFmpeg (待完善)
# if(MINGW)
#     set(FFMPEG_DIR "D:/Qt/ffmpeg-n6.1-latest-win64-lgpl-shared-6.1")
#     target_include_directories(${PROJECT_NAME} PRIVATE "${FFMPEG_DIR}/include")
#     target_link_libraries(${PROJECT_NAME} PRIVATE
#         "${FFMPEG_DIR}/lib/libavcodec.dll.a"
#         "${FFMPEG_DIR}/lib/libavfilter.dll.a"
#         "${FFMPEG_DIR}/lib/libavformat.dll.a"
#         "${FFMPEG_DIR}/lib/libavutil.dll.a"
#         "${FFMPEG_DIR}/lib/libswresample.dll.a"
#         "${FFMPEG_DIR}/lib/libswscale.dll.a"
#     )
# endif()
