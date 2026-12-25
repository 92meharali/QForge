find_package(OpenGL)

set(IMGUI_DIR ${CMAKE_SOURCE_DIR}/third_party/imgui-1.90.4)

add_executable(quantum-lab
    app.cpp
    account.cpp
    profiles.cpp
    workbench.cpp
    gate_art.cpp
    examples.cpp
    explain.cpp
    guide.cpp
    writer.cpp
    runner.cpp
    code_view.cpp
    widgets.cpp
    util.cpp
    vqe_view.cpp
    qaoa_view.cpp
    ${IMGUI_DIR}/imgui.cpp
    ${IMGUI_DIR}/imgui_draw.cpp
    ${IMGUI_DIR}/imgui_tables.cpp
    ${IMGUI_DIR}/imgui_widgets.cpp
    ${IMGUI_DIR}/backends/imgui_impl_glfw.cpp
    ${IMGUI_DIR}/backends/imgui_impl_opengl3.cpp
)

target_include_directories(quantum-lab PRIVATE
    ${IMGUI_DIR}
    ${IMGUI_DIR}/backends
)

find_package(Threads REQUIRED)
target_link_libraries(quantum-lab PRIVATE quantum-core glfw Threads::Threads)

if(WIN32)
    target_link_libraries(quantum-lab PRIVATE opengl32 comdlg32 shell32)
    if(MINGW)
        # Keep the exe usable on its own: no MinGW runtime DLLs beside it.
        target_link_options(quantum-lab PRIVATE -static -static-libgcc -static-libstdc++)
    endif()
else()
    target_link_libraries(quantum-lab PRIVATE OpenGL::GL)
endif()

target_compile_definitions(quantum-lab PRIVATE IMGUI_DISABLE_OBSOLETE_FUNCTIONS)

set(resource_dir "$<TARGET_FILE_DIR:quantum-lab>")
if(APPLE)
    target_sources(quantum-lab PRIVATE mac_dialog.mm)
    target_link_libraries(quantum-lab PRIVATE "-framework Cocoa")
    target_compile_definitions(quantum-lab PRIVATE GL_SILENCE_DEPRECATION)
    set_target_properties(quantum-lab PROPERTIES
        MACOSX_BUNDLE TRUE OUTPUT_NAME QForge
        MACOSX_BUNDLE_GUI_IDENTIFIER "dev.meharali.qforge"
        MACOSX_BUNDLE_BUNDLE_NAME QForge
        MACOSX_BUNDLE_ICON_FILE QForge.icns
        MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}")
    set(resource_dir "$<TARGET_BUNDLE_CONTENT_DIR:quantum-lab>/Resources")
endif()

file(GLOB examples CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/presets/*.json")
set_property(TARGET quantum-lab APPEND PROPERTY LINK_DEPENDS "${examples}")
add_custom_command(TARGET quantum-lab POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_SOURCE_DIR}/presets "${resource_dir}/presets"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_SOURCE_DIR}/packaging/licenses "${resource_dir}/licenses"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${IMGUI_DIR}/misc/fonts/Roboto-Medium.ttf
        ${IMGUI_DIR}/misc/fonts/Cousine-Regular.ttf "${resource_dir}"
)

if(APPLE)
    # The app draws its own icon.
    add_custom_command(TARGET quantum-lab POST_BUILD
        COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/make-icns.sh "$<TARGET_FILE:quantum-lab>" "${resource_dir}/QForge.icns"
        VERBATIM)
endif()
