add_library(plague_sdl3 STATIC sdl3.c)
target_include_directories(plague_sdl3 PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(plague_sdl3 PUBLIC plague_scheme_embed SDL3::SDL3)
