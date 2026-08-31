QT       += core gui serialport multimedia
QT       += opengl
QT       += openglwidgets
DEFINES += __STDC_CONSTANT_MACROS

greaterThan(QT_MAJOR_VERSION, 4): QT += widgets

win32-msvc* {
    QMAKE_CXXFLAGS += /wd4100
    QMAKE_CXXFLAGS += /utf-8
    QMAKE_PROJECT_DEPTH = 0
} else {
    QMAKE_CXXFLAGS += -Wno-unused-parameter
}


CONFIG += force_debug_info


# QMAKE_CXXFLAGS_DEBUG += -gstabs+

CONFIG += c++17

# You can make your code fail to compile if it uses deprecated APIs.
# In order to do so, uncomment the following line.
#DEFINES += QT_DISABLE_DEPRECATED_BEFORE=0x060000    # disables all the APIs deprecated before Qt 6.0.0

win32:mingw {
    # MinGW 的配置
    # hpp files
    INCLUDEPATH += D:\openCV\build-opencv-4.10.0-Desktop_Qt_6_5_3_MinGW_64_bit-Debug\install\include
    INCLUDEPATH += D:\openCV\build-opencv-4.10.0-Desktop_Qt_6_5_3_MinGW_64_bit-Debug\install\include\opencv2

    INCLUDEPATH += D:\openCV\build-freetype-2.13.3-Desktop_Qt_6_5_3_MinGW_64_bit-Debug\install\include\freetype2
    INCLUDEPATH += D:\openCV\build-freetype-2.13.3-Desktop_Qt_6_5_3_MinGW_64_bit-Debug\install\include\freetype2\freetype

    # dll.a files
    LIBS += D:\openCV\build-opencv-4.10.0-Desktop_Qt_6_5_3_MinGW_64_bit-Debug\install\x64\mingw\lib\libopencv*
    LIBS += D:\openCV\build-freetype-2.13.3-Desktop_Qt_6_5_3_MinGW_64_bit-Debug\install\lib\lib*

    # ffmpeg
    INCLUDEPATH +=  D:\Qt\ffmpeg-n6.1-latest-win64-lgpl-shared-6.1/include
    LIBS +=         D:\Qt\ffmpeg-n6.1-latest-win64-lgpl-shared-6.1/lib/libavcodec.dll.a       \
                    D:\Qt\ffmpeg-n6.1-latest-win64-lgpl-shared-6.1/lib/libavfilter.dll.a      \
                    D:\Qt\ffmpeg-n6.1-latest-win64-lgpl-shared-6.1/lib/libavformat.dll.a      \
                    D:\Qt\ffmpeg-n6.1-latest-win64-lgpl-shared-6.1/lib/libavutil.dll.a        \
                    D:\Qt\ffmpeg-n6.1-latest-win64-lgpl-shared-6.1/lib/libswresample.dll.a    \
                    D:\Qt\ffmpeg-n6.1-latest-win64-lgpl-shared-6.1/lib/libswscale.dll.a
}

msvc {
    INCLUDEPATH += D:/opencv/opencv-4.10.0/build/Desktop_Qt_6_9_3_MSVC2022_64bit-RelWithDebInfo/install/include
    INCLUDEPATH += D:/opencv/opencv-4.10.0/build/Desktop_Qt_6_9_3_MSVC2022_64bit-RelWithDebInfo/install/include/opencv2

    LIBS += -LD:/opencv/opencv-4.10.0/build/Desktop_Qt_6_9_3_MSVC2022_64bit-RelWithDebInfo/install/lib
    LIBS += -lopencv_core4100
    LIBS += -lopencv_imgproc4100
    LIBS += -lopencv_highgui4100
    LIBS += -lopencv_features2d4100
    LIBS += -lopencv_imgcodecs4100
    LIBS += -lopencv_flann4100
    LIBS += -lopencv_objdetect4100
    LIBS += -lopencv_videoio4100
    LIBS += -lopencv_calib3d4100



    INCLUDEPATH += "D:\Program Files\Qt\ffmpeg-n6.1-latest-win64-lgpl-shared-6.1\include"
    LIBS += -L"D:\Program Files\Qt\ffmpeg-n6.1-latest-win64-lgpl-shared-6.1\lib"
    LIBS += \
        -lavcodec \
        -lavformat \
        -lavfilter \
        -lavutil \
        -lswresample \
        -lswscale

}



SOURCES += \
    detectprocess.cpp \
    frameprocessorworker.cpp \
    glwidget.cpp \
    imageprocessor.cpp \
    imagewidget_2.cpp \
    main.cpp \
    mainwindow.cpp \
    mcv.cpp \
    player/avpacketqueue.cpp \
    player/decodethread.cpp \
    player/demuxthread.cpp \
    player/player.cpp \
    player/qaudioplayer.cpp \
    serialframeparser.cpp \
    sudokuwidget.cpp \
    xe_qtcvutils.cpp \
    xeimage.cpp

HEADERS += \
    detectprocess.h \
    frameprocessorworker.h \
    glwidget.h \
    imageprocessor.h \
    imagewidget.h \
    imagewidget_2.h \
    mainwindow.h \
    mcv.h \
    player/avpacketqueue.h \
    player/decodethread.h \
    player/demuxthread.h \
    player/player.h \
    player/qaudioplayer.h \
    player/queue.h \
    player/thread.h \
    serialframeparser.h \
    sudokuwidget.h \
    xe_qtcvutils.h \
    xeimage.h

FORMS += \
    imagewidget.ui \
    imagewidget_2.ui \
    mainwindow.ui \
    sudokuwidget.ui

# Default rules for deployment.
qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target



DISTFILES += \
    README.md \
    opencv_help.md \
    player/10_minutes.mp4 \
    player/billie_jean.mp4

RESOURCES += \
    res.qrc
