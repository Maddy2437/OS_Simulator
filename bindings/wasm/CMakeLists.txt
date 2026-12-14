add_executable(kernelx_web Session.cpp Views.cpp)
target_link_libraries(kernelx_web PRIVATE kernelx_engine)
kernelx_warnings(kernelx_web)
target_compile_options(kernelx_web PRIVATE -fexceptions)
target_link_options(kernelx_web PRIVATE
    -lembind -fexceptions --no-entry -sMODULARIZE=1 -sEXPORT_ES6=1
    -sALLOW_MEMORY_GROWTH=1 -sENVIRONMENT=worker,node -sFILESYSTEM=0)
set_target_properties(kernelx_web PROPERTIES
    SUFFIX ".mjs" OUTPUT_NAME "kernelx"
    RUNTIME_OUTPUT_DIRECTORY "${PROJECT_SOURCE_DIR}/frontend/public/engine")
