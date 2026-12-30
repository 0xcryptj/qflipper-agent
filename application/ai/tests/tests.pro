QT += testlib network
CONFIG += testcase console
CONFIG -= debug_and_release app_bundle
TARGET = aitools_test
INCLUDEPATH += $$PWD/.. $$PWD/../../../backend
SOURCES += aitools_test.cpp ../agentconfig.cpp ../aitools.cpp ../openroutersignin.cpp ../weblink.cpp
HEADERS += ../agentconfig.h ../aitools.h ../openroutersignin.h ../weblink.h
