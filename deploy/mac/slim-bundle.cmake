# SPDX-FileCopyrightText: (C) 2026 Seamline contributors
# SPDX-License-Identifier: MIT

# Remove what the deployed app never loads. Run before signing.
# Usage: cmake -DAPP=<bundle> -DARCHS=<architectures> -P slim-bundle.cmake

set(_contents "${APP}/Contents")

# The app draws only SVG and PNG images, and Qt uses the system's TLS because
# the bundle has no OpenSSL library for that backend to load.
file(REMOVE_RECURSE "${_contents}/PlugIns/imageformats")
file(REMOVE
  "${_contents}/PlugIns/tls/libqopensslbackend.dylib"
  "${_contents}/PlugIns/tls/libqcertonlybackend.dylib"
)
if(NOT EXISTS "${_contents}/PlugIns/tls/libqsecuretransportbackend.dylib")
  message(FATAL_ERROR "The Secure Transport plugin is missing, updates could not be downloaded")
endif()

# Qt's official frameworks are universal. Keep the architecture the app runs on.
list(LENGTH ARCHS _count)
if(_count EQUAL 1)
  file(GLOB _libraries
    "${_contents}/Frameworks/*.framework/Versions/A/Qt*"
    "${_contents}/Frameworks/*.dylib"
    "${_contents}/PlugIns/*/*.dylib"
  )
  foreach(_file IN LISTS _libraries)
    execute_process(COMMAND lipo -archs "${_file}"
      OUTPUT_VARIABLE _found OUTPUT_STRIP_TRAILING_WHITESPACE COMMAND_ERROR_IS_FATAL ANY)
    if(NOT _found STREQUAL ARCHS)
      execute_process(COMMAND lipo "${_file}" -thin ${ARCHS} -output "${_file}" COMMAND_ERROR_IS_FATAL ANY)
    endif()
  endforeach()
endif()

# Drop local symbols. Global names stay, so crash reports remain readable.
file(GLOB _programs "${_contents}/MacOS/*")
foreach(_file IN LISTS _programs)
  execute_process(COMMAND strip -x "${_file}" COMMAND_ERROR_IS_FATAL ANY)
endforeach()
