add_executable(ni-editor main.cpp)
target_link_libraries(ni-editor PRIVATE ni_ui)
target_compile_definitions(ni-editor PRIVATE NI_VERSION="${PROJECT_VERSION}")
set_target_properties(ni-editor PROPERTIES WIN32_EXECUTABLE ON MACOSX_BUNDLE ON)
