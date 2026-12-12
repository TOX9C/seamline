# SPDX-FileCopyrightText: (C) 2024, 2026 Chris Rizzitello <sithlord48@gmail.com>
# SPDX-FileCopyrightText: (C) 2012 - 2024 Symless Ltd
# SPDX-FileCopyrightText: (C) 2009 - 2012 Nick Bolton
# SPDX-License-Identifier: MIT

add_library(client STATIC
  Client.cpp
  Client.h
  ServerProxy.cpp
  ServerProxy.h
  ServerProxy1_7.cpp
  ServerProxy1_7.h
  ServerProxy1_8.cpp
  ServerProxy1_8.h
  ServerProxy1_9.cpp
  ServerProxy1_9.h
  ServerProxy1_10.cpp
  ServerProxy1_10.h
  ServerProxy1_11.cpp
  ServerProxy1_11.h
  ServerProxy1_12.h
  ServerProxy1_12.cpp
)

target_link_libraries(client PUBLIC common)

if(APPLE)
  target_sources(client PRIVATE MacAudioCapture.mm MacMicrophoneCapture.mm)
  set_source_files_properties(MacAudioCapture.mm MacMicrophoneCapture.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
  target_link_libraries(client PRIVATE "-framework AVFoundation" "-framework CoreMedia" "-framework AVFAudio" "-framework CoreAudio" "-framework Foundation")

  option(SEAMLINE_KANATA "Enable physical keyboard input through Kanata" ON)
  if(SEAMLINE_KANATA)
    find_program(CARGO_EXECUTABLE cargo REQUIRED)
    set(kanata_dir "${CMAKE_CURRENT_SOURCE_DIR}/kanata")
    set(kanata_target "${CMAKE_BINARY_DIR}/kanata")
    set(kanata_lib "${kanata_target}/release/libseamline_kanata.a")
    set(kanata_env)
    if(CMAKE_OSX_DEPLOYMENT_TARGET)
      list(APPEND kanata_env "MACOSX_DEPLOYMENT_TARGET=${CMAKE_OSX_DEPLOYMENT_TARGET}")
    endif()
    add_custom_command(
      OUTPUT "${kanata_lib}"
      COMMAND "${CMAKE_COMMAND}" -E env ${kanata_env}
              "${CARGO_EXECUTABLE}" build --release --locked --target-dir "${kanata_target}"
      WORKING_DIRECTORY "${kanata_dir}"
      DEPENDS kanata/Cargo.toml kanata/Cargo.lock kanata/src/lib.rs
      VERBATIM
    )
    add_custom_target(kanata_engine DEPENDS "${kanata_lib}")
    add_dependencies(client kanata_engine)
    target_compile_definitions(client PRIVATE SEAMLINE_KANATA)
    target_sources(client PRIVATE MacKanata.cpp MacKanata.h)
    target_link_libraries(client PRIVATE "${kanata_lib}" "-framework Security" "-framework CoreGraphics")
  endif()
endif()
