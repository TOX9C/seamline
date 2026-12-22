# SPDX-FileCopyrightText: (C) 2024 Chris Rizzitello <sithlord48@gmail.com>
# SPDX-License-Identifier: MIT

# HACK This is set when the files is included so its the real path
# calling CMAKE_CURRENT_LIST_DIR after include would return the wrong scope var
set(MY_DIR ${CMAKE_CURRENT_LIST_DIR})
set(OSX_BUNDLE ${BUILD_OSX_BUNDLE})

set(OS_STRING "macos-${BUILD_ARCHITECTURE}")

set(SEAMLINE_CODESIGN_ID "-" CACHE STRING "codesign identity for the app bundle; '-' signs ad-hoc")

if (OSX_BUNDLE)
  set(_app "\${CMAKE_INSTALL_PREFIX}/${CMAKE_PROJECT_PROPER_NAME}.app")
  if (APPLE_CODESIGN_DEV)
    install(CODE "execute_process(COMMAND
      \"${DEPLOYQT}\" \"${_app}\"
      -hardened-runtime -timestamp \"-codesign=${APPLE_CODESIGN_DEV}\"
      COMMAND_ERROR_IS_FATAL ANY
    )")
  else()
    set(_deploy_args)
    if(Qt6_VERSION VERSION_GREATER_EQUAL "6.11")
      set(_deploy_args -no-codesign)
    endif()
    set(_archs "${CMAKE_OSX_ARCHITECTURES}")
    if(NOT _archs)
      set(_archs "${CMAKE_SYSTEM_PROCESSOR}")
    endif()
    install(CODE "
      execute_process(COMMAND \"${DEPLOYQT}\" \"${_app}\" ${_deploy_args} COMMAND_ERROR_IS_FATAL ANY)
      execute_process(COMMAND \"${CMAKE_COMMAND}\" \"-DAPP=${_app}\" \"-DARCHS=${_archs}\"
        -P \"${MY_DIR}/slim-bundle.cmake\" COMMAND_ERROR_IS_FATAL ANY)
      execute_process(COMMAND /usr/bin/codesign --force --deep --sign \"${SEAMLINE_CODESIGN_ID}\" \"${_app}\" COMMAND_ERROR_IS_FATAL ANY)
    ")
    unset(_deploy_args)
    unset(_archs)
  endif()
  unset(_app)
  set(CPACK_PACKAGE_ICON "${MY_DIR}/dmg-volume.icns")
  set(CPACK_DMG_BACKGROUND_IMAGE "${MY_DIR}/dmg-background.tiff")
  set(CPACK_DMG_DS_STORE_SETUP_SCRIPT "${MY_DIR}/generate_ds_store.applescript")
  set(CPACK_DMG_VOLUME_NAME "${CMAKE_PROJECT_PROPER_NAME}")
  set(CPACK_DMG_SLA_USE_RESOURCE_FILE_LICENSE ON)
  set(CPACK_GENERATOR "DragNDrop")
  # LZMA, readable since macOS 10.15
  set(CPACK_DMG_FORMAT "ULMO")
endif()
