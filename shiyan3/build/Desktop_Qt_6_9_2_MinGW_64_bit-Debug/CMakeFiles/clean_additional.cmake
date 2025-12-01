# Additional clean files
cmake_minimum_required(VERSION 3.16)

if("${CONFIG}" STREQUAL "" OR "${CONFIG}" STREQUAL "Debug")
  file(REMOVE_RECURSE
  "CMakeFiles\\shiyan3_autogen.dir\\AutogenUsed.txt"
  "CMakeFiles\\shiyan3_autogen.dir\\ParseCache.txt"
  "shiyan3_autogen"
  )
endif()
