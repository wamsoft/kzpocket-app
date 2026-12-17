add_executable(kzapp_hello main.cpp)
target_link_libraries(kzapp_hello PRIVATE kzpocket_app)
# UI (data/hello.pkb) は tools/build_ui.sh examples/hello/ui で作り、実行ファイルの隣の data/ に置く
add_custom_command(TARGET kzapp_hello POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:kzapp_hello>/data"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/ui/dist/hello.pkb" "$<TARGET_FILE_DIR:kzapp_hello>/data/hello.pkb"
    VERBATIM)
