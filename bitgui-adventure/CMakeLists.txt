cmake_minimum_required(VERSION 3.20)
project(PlagueCave LANGUAGES C CXX)
include(../cmake/BitGuiApp.cmake)
add_bitgui_app(bitgui_adventure adventure.scm lib/cave/world.sld lib/cave/art.sld)
include(CTest)
if(BUILD_TESTING)
    add_test(NAME adventure_walkthrough COMMAND bitgui_adventure --walkthrough)
endif()
add_custom_command(TARGET bitgui_adventure POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/OPEN-ADVENTURE-LICENSE"
            "$<TARGET_FILE_DIR:bitgui_adventure>/OPEN-ADVENTURE-LICENSE" VERBATIM)
