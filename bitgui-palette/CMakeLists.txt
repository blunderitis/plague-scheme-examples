cmake_minimum_required(VERSION 3.20)
project(PlaguePalette LANGUAGES C CXX)
include(../cmake/BitGuiApp.cmake)
add_bitgui_app(bitgui_palette palette.scm)
