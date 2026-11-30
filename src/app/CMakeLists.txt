add_executable(ni-editor main.cpp)
target_link_libraries(ni-editor PRIVATE ni_ui)
target_compile_definitions(ni-editor PRIVATE NI_VERSION="${PROJECT_VERSION}")
set_target_properties(ni-editor PROPERTIES
  WIN32_EXECUTABLE ON
  MACOSX_BUNDLE ON
  OUTPUT_NAME "NI Editor"
  MACOSX_BUNDLE_GUI_IDENTIFIER com.namitaly.nieditor
  MACOSX_BUNDLE_BUNDLE_NAME "NI Editor"
  MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION}
  MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION})

if(APPLE)
  install(TARGETS ni-editor BUNDLE DESTINATION .)
  install(DIRECTORY ${CMAKE_SOURCE_DIR}/assets/ DESTINATION "NI Editor.app/Contents/Resources/assets")
elseif(WIN32)
  install(TARGETS ni-editor RUNTIME DESTINATION .)
  install(DIRECTORY ${CMAKE_SOURCE_DIR}/assets/ DESTINATION assets)
else()
  install(TARGETS ni-editor RUNTIME DESTINATION bin)
  install(DIRECTORY ${CMAKE_SOURCE_DIR}/assets/ DESTINATION share/ni-editor/assets)
endif()
