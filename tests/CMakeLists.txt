add_executable(retronomicon-sdl-tests test_sdl_raw_input.cpp)
target_link_libraries(retronomicon-sdl-tests PRIVATE retronomicon-sdl Catch2::Catch2WithMain)
target_compile_definitions(retronomicon-sdl-tests PRIVATE SDL_MAIN_HANDLED)

include("${RETRO_DIR}/cmake/RetronomiconTests.cmake")
retronomicon_register_tests(retronomicon-sdl-tests)
