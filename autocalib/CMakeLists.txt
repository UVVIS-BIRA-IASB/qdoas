add_executable(autocalib
  ../common/CPreferences.cpp
  ../common/CPreferences.h
  ../common/CHelpSystem.cpp
  ../common/CHelpSystem.h
  ../resources/autocalib.qrc
  ../resources/qdoas.icns
  CCalibConfigHandler.cpp
  CCalibConfigHandler.h
  CCalibConfigWriter.cpp
  CCalibConfigWriter.h
  CCalibEngineController.cpp
  CCalibEngineController.h
  CWMain.cpp
  CWMain.h
  CWCalibTabGeneral.cpp
  CWCalibTabGeneral.h
  calibtool.cpp
)

add_definitions(-DAPP_AUTOCALIB)

target_compile_features(autocalib PUBLIC cxx_std_11)
target_link_libraries(autocalib
  engine mediate common
  Qt::Widgets Qt::PrintSupport
  PkgConfig::LIBXMLXX
  )
target_include_directories(autocalib PRIVATE
  ${QWT_INCLUDE_DIR}
)

if(unofficial-qwt_FOUND)
  target_link_libraries(autocalib unofficial::qwt::qwt)
else()
  target_link_libraries(autocalib ${QWT_LIBRARY})
endif()

if((DEFINED VCPKG_TARGET_TRIPLET) AND MSVC)
  add_custom_command(TARGET autocalib POST_BUILD
    COMMAND Qt6::windeployqt
    ARGS $<TARGET_FILE:autocalib>
  )
endif()

if(APPLE)
  set(INSTALL_DEST qdoas.app/Contents/MacOS)
else()
  set(INSTALL_DEST ${BIN_PREFIX})
endif()

install(TARGETS autocalib DESTINATION ${INSTALL_DEST} COMPONENT gui-tools)
