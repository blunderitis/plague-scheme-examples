cmake_minimum_required(VERSION 3.20)
project(Arthur)

if(POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW)
endif()

include(FetchContent)
FetchContent_Declare(
    raylib
    URL https://github.com/raysan5/raylib/archive/master.tar.gz
)
FetchContent_MakeAvailable(raylib)

include("${CMAKE_CURRENT_LIST_DIR}/../cmake/PlagueScheme.cmake")
add_executable(Arthur src/main.cpp src/Rules.cpp)
target_compile_features(Arthur PRIVATE cxx_std_17)
add_custom_target(arthur_campaign
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:Arthur>"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/campaign.scm" "$<TARGET_FILE_DIR:Arthur>/campaign.scm"
    VERBATIM)
add_dependencies(Arthur arthur_campaign)
target_include_directories(Arthur PRIVATE src)
target_link_libraries(Arthur raylib plague_scheme_embed)
include(CTest)
if(BUILD_TESTING)
    add_executable(test_campaign tests/campaign.cpp src/Rules.cpp)
    target_compile_features(test_campaign PRIVATE cxx_std_17)
    target_include_directories(test_campaign PRIVATE src)
    target_link_libraries(test_campaign PRIVATE plague_scheme_embed)
    add_test(NAME arthur_campaign_rules COMMAND test_campaign "${CMAKE_CURRENT_SOURCE_DIR}/campaign.scm")
endif()
