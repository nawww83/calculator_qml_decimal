CONFIG -= qt

CONFIG += use_simd
CONFIG += c++20
QMAKE_CXXFLAGS += -msse4.2

TEMPLATE = lib
DEFINES += CALCULUS_LIBRARY

TARGET = calculus
win32:CONFIG(debug, debug|release): TARGET = calculusd  # Добавит 'd' в конце для Debug

include(../config.pri)

QMAKE_CXXFLAGS += -fwrapv

QMAKE_CXXFLAGS += -std=c++20

SOURCES += \
    calculus.cpp \
    u128_utils.cpp

HEADERS += \
    calculus_global.h \
    calculus.h \
    decimal.h \
    cpu_topology.hpp \
    ecm_factorizer.hpp \
    pollard.hpp \
    lfsr.h \
    rand_u128.h \
    random_gen.h \
    sign.h \
    singular.h \
    i128.hpp \
    u128.hpp \
    ubig.hpp \
    ulow.hpp \
    siqs.hpp \
    defines.h \
    u128_utils.hpp \
    u128_utils.h

# Default rules for deployment.
unix {
    target.path = /usr/lib
}
!isEmpty(target.path): INSTALLS += target
