# Additional clean files
cmake_minimum_required(VERSION 3.16)

if("${CONFIG}" STREQUAL "" OR "${CONFIG}" STREQUAL "Release")
  file(REMOVE_RECURSE
  "CMakeFiles/lemonyde_autogen.dir/AutogenUsed.txt"
  "CMakeFiles/lemonyde_autogen.dir/ParseCache.txt"
  "lemonyde_autogen"
  )
endif()
