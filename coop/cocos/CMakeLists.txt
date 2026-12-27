set(COCOS2DX_ROOT "" CACHE PATH "Location of a prepared Cocos2d-x 4 desktop SDK")

if(NOT TARGET cocos2d)
    if(NOT EXISTS "${COCOS2DX_ROOT}/cmake/Modules/CocosBuildSet.cmake")
        message(FATAL_ERROR "Set COCOS2DX_ROOT to a Cocos2d-x 4 SDK with external dependencies.")
    endif()
    set(COCOS2DX_ROOT_PATH "${COCOS2DX_ROOT}")
    list(PREPEND CMAKE_MODULE_PATH "${COCOS2DX_ROOT_PATH}/cmake/Modules")
    include(CocosBuildSet)
    add_subdirectory("${COCOS2DX_ROOT_PATH}/cocos" "${ENGINE_BINARY_PATH}/cocos/core")
endif()

add_library(deck_coop_scene STATIC LanScene.cpp)
target_include_directories(deck_coop_scene PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(deck_coop_scene PUBLIC deck_coop cocos2d)
if(WIN32)
    target_compile_definitions(deck_coop_scene PRIVATE NOMINMAX)
endif()

if(NOT COOP_STANDALONE)
    return()
endif()

if(APPLE)
    add_executable(coop_desktop MACOSX_BUNDLE App.cpp)
    set_target_properties(coop_desktop PROPERTIES
        MACOSX_BUNDLE_BUNDLE_NAME "Mist Furnace Co-op"
        MACOSX_BUNDLE_GUI_IDENTIFIER "org.course.deckbuilder.coop"
        MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/Info.plist.in")
else()
    add_executable(coop_desktop App.cpp)
endif()
target_link_libraries(coop_desktop PRIVATE deck_coop_scene deck_coop_adventure)
if(WIN32 AND COMMAND cocos_copy_target_dll)
    cocos_copy_target_dll(coop_desktop)
endif()
