# cmake -DSRC=a -DDST=b -P copy_once.cmake : copies a settings file next to a program the first
# time only, so edits made to the copy in the build folder are never overwritten.
if(NOT EXISTS "${DST}")
  configure_file("${SRC}" "${DST}" COPYONLY)
endif()
