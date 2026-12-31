# The setup program of the AppImage: picks the disc and shows how the game is built (setup.cpp), in the look of our
# menu. The work itself is done by install.py. Built by tools/setup-appimage.sh with the portable toolchain.
cmake_minimum_required(VERSION 3.20)
project(frontschweine_setup C CXX)
set(CMAKE_CXX_STANDARD 17)
set(ROOT ${CMAKE_CURRENT_LIST_DIR}/..)
set(IMGUI ${ROOT}/recomp-ui/src/third_party/imgui)
find_package(SDL3 CONFIG REQUIRED)
add_executable(setup setup.cpp
    ${ROOT}/menu/hm_core.cpp ${ROOT}/menu/hm_draw.cpp ${ROOT}/menu/hm_text.cpp ${ROOT}/menu/hm_common.cpp ${ROOT}/menu/hm_ini.cpp
    ${IMGUI}/imgui.cpp ${IMGUI}/imgui_draw.cpp ${IMGUI}/imgui_tables.cpp ${IMGUI}/imgui_widgets.cpp ${IMGUI}/backends/imgui_impl_opengl3.cpp)
target_include_directories(setup PRIVATE ${ROOT}/menu ${ROOT}/recomp-ui/src ${ROOT}/recomp-ui/src/common ${IMGUI} ${IMGUI}/backends)
target_link_libraries(setup PRIVATE SDL3::SDL3 GL ${CMAKE_DL_LIBS})
target_link_options(setup PRIVATE -static-libstdc++)
