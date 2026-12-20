# inkpage - a simple PDF editor for Linux
# Copyright (C) 2026 Ludovic Mercier
#
# This program is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation, either version 3 of the License, or
# (at your option) any later version.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with this program.  If not, see <https://www.gnu.org/licenses/>.

add_library(PredictiveTextPlugin SHARED
    predictiveengine.cpp
    predictivegrammar.cpp
    predictivekeymap.cpp
    predictivetextcontroller.cpp
    predictivetextplugin.cpp
    predictivetextpopup.cpp
    predictivetextservice.cpp
    predictivetextsettings.cpp
    predictivetextsettingsdialog.cpp
    predictivewordlist.cpp
)

# The word lists are found relative to the application (bin/inkpage):
# share/inkpage/predictive, in the build tree and once installed
set(INKPAGE_INSTALL_PREDICTIVE_TEXT_DIR ${PDF4QT_INSTALL_SHARE_DIR}/inkpage/predictive)
cmake_path(RELATIVE_PATH INKPAGE_INSTALL_PREDICTIVE_TEXT_DIR
           BASE_DIRECTORY "${PDF4QT_INSTALL_BIN_DIR}"
           OUTPUT_VARIABLE INKPAGE_PREDICTIVE_TEXT_RELATIVE_PATH)
target_compile_definitions(PredictiveTextPlugin PRIVATE PREDICTIVE_TEXT_DATA_RELATIVE_PATH="${INKPAGE_PREDICTIVE_TEXT_RELATIVE_PATH}")

set(INKPAGE_PREDICTIVE_TEXT_DATA
    ${CMAKE_CURRENT_SOURCE_DIR}/data/en_US.words.tsv
    ${CMAKE_CURRENT_SOURCE_DIR}/data/fr_FR.elisions.tsv
    ${CMAKE_CURRENT_SOURCE_DIR}/data/fr_FR.words.tsv
)
file(COPY ${INKPAGE_PREDICTIVE_TEXT_DATA} DESTINATION ${CMAKE_BINARY_DIR}/${INKPAGE_INSTALL_PREDICTIVE_TEXT_DIR})

target_link_libraries(PredictiveTextPlugin PRIVATE Pdf4QtLibCore Pdf4QtLibWidgets Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Concurrent)

set_target_properties(PredictiveTextPlugin PROPERTIES
                      VERSION ${PDF4QT_VERSION}
                      SOVERSION ${PDF4QT_VERSION}
                      LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/${PDF4QT_PLUGINS_DIR}
                      RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/${PDF4QT_PLUGINS_DIR})

install(TARGETS PredictiveTextPlugin RUNTIME DESTINATION ${PDF4QT_PLUGINS_DIR} LIBRARY DESTINATION ${PDF4QT_PLUGINS_DIR})
install(FILES ${INKPAGE_PREDICTIVE_TEXT_DATA} DESTINATION ${INKPAGE_INSTALL_PREDICTIVE_TEXT_DIR})
