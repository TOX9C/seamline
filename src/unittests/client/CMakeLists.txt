# SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
# SPDX-License-Identifier: MIT

if(WIN32)
  set(extra_libs version)
endif()

create_test(
  NAME ServerProxyTests
  DEPENDS client
  LIBS arch base io mt net platform server app ${extra_libs}
  SOURCE ServerProxyTests.cpp
  WORKING_DIRECTORY "${CMAKE_BINARY_DIR}/src/lib/client"
)

create_test(
  NAME DisplayProtocolTests
  DEPENDS client
  LIBS arch base io mt net platform server app ${extra_libs}
  SOURCE DisplayProtocolTests.cpp
  WORKING_DIRECTORY "${CMAKE_BINARY_DIR}/src/lib/client"
)

create_test(
  NAME AudioProtocolTests
  DEPENDS client
  LIBS arch base io mt net platform server app ${extra_libs}
  SOURCE AudioProtocolTests.cpp
  WORKING_DIRECTORY "${CMAKE_BINARY_DIR}/src/lib/client"
)

create_test(
  NAME PhysicalKeyboardTests
  DEPENDS client
  LIBS arch base io mt net platform server app ${extra_libs}
  SOURCE PhysicalKeyboardTests.cpp
  WORKING_DIRECTORY "${CMAKE_BINARY_DIR}/src/lib/client"
)
if(APPLE AND SEAMLINE_KANATA)
  target_compile_definitions(PhysicalKeyboardTests PRIVATE SEAMLINE_KANATA)
endif()
