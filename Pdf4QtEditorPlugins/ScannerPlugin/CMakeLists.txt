# MIT License
#
# Copyright (c) 2018-2026 Jakub Melka and Contributors
#
# Permission is hereby granted, free of charge, to any person obtaining a copy
# of this software and associated documentation files (the "Software"), to deal
# in the Software without restriction, including without limitation the rights
# to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
# copies of the Software, and to permit persons to whom the Software is
# furnished to do so, subject to the following conditions:
#
# The above copyright notice and this permission notice shall be included in all
# copies or substantial portions of the Software.
#
# THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
# IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
# FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
# AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
# LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
# OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
# SOFTWARE.

# The scanners are driven by SANE (Debian package libsane-dev to build, libsane1 to run)
find_library(SANE_LIBRARY sane)
find_path(SANE_INCLUDE_DIR sane/sane.h)

if(NOT SANE_LIBRARY OR NOT SANE_INCLUDE_DIR)
    if(INKPAGE_SCANNER_REQUIRED)
        message(FATAL_ERROR "SANE was not found, but INKPAGE_SCANNER_REQUIRED is ON: the Scanner plugin must be built. Install libsane-dev or set INKPAGE_SCANNER_REQUIRED=OFF.")
    endif()
    message(STATUS "SANE (libsane-dev) not found: the Scanner plugin is not built")
    return()
endif()

add_library(ScannerPlugin SHARED
    sanescannerbackend.cpp
    scandialog.cpp
    scannerbackend.cpp
    scannedpdfbuilder.cpp
    scannerplugin.cpp
    icons.qrc
)

target_include_directories(ScannerPlugin PRIVATE ${SANE_INCLUDE_DIR})
target_link_libraries(ScannerPlugin PRIVATE Pdf4QtLibCore Pdf4QtLibWidgets Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Concurrent ${SANE_LIBRARY})

set_target_properties(ScannerPlugin PROPERTIES
                      VERSION ${PDF4QT_VERSION}
                      SOVERSION ${PDF4QT_VERSION}
                      LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/${PDF4QT_PLUGINS_DIR}
                      RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/${PDF4QT_PLUGINS_DIR})

install(TARGETS ScannerPlugin RUNTIME DESTINATION ${PDF4QT_PLUGINS_DIR} LIBRARY DESTINATION ${PDF4QT_PLUGINS_DIR})
