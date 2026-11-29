find_package(SDL2 REQUIRED)

arduino_sketch(status-bar status-bar.ino LIBRARIES TinyMaterialDesign SDL2::SDL2)
target_compile_definitions(status-bar PRIVATE TINYGPU_AUTO_NAMESPACE
                           TINYMD_AUTO_NAMESPACE)
