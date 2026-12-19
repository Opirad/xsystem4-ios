# Prefer pre-installed static Freetype from the iOS staging prefix.
if (NOT TARGET Freetype::Freetype)
  find_path(FREETYPE_INCLUDE_DIR ft2build.h
    PATHS ${CMAKE_STAGING_PREFIX}/include/freetype2 ${CMAKE_STAGING_PREFIX}/include
    NO_DEFAULT_PATH)
  find_library(FREETYPE_LIBRARY NAMES freetype freetyped
    PATHS ${CMAKE_STAGING_PREFIX}/lib
    NO_DEFAULT_PATH)
  if (FREETYPE_INCLUDE_DIR AND FREETYPE_LIBRARY)
    add_library(Freetype::Freetype STATIC IMPORTED)
    set_target_properties(Freetype::Freetype PROPERTIES
      IMPORTED_LOCATION "${FREETYPE_LIBRARY}"
      INTERFACE_INCLUDE_DIRECTORIES "${FREETYPE_INCLUDE_DIR}")
    set(Freetype_FOUND TRUE)
  endif()
endif()
