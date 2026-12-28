message(STATUS "==== Processing ${CMAKE_CURRENT_LIST_FILE} ====")

# Add submodules inside lib/
link_libraries(Retronomicon::Graphics)
add_subdirectory(graphics)
add_subdirectory(manager)
add_subdirectory(input)
add_subdirectory(asset)
#add_subdirectory(math)

# Define the main retronomicon engine library
add_library(retronomicon-sdl)

# Link subsystem libraries
target_link_libraries(retronomicon-sdl
    PUBLIC
        retronomicon
        retronomicon-sdl-graphics
        retronomicon-sdl-asset
        retronomicon-sdl-manager
        retronomicon-sdl-input
        SDL2
        SDL2_ttf
)

# Later you can easily extend here:
# add_subdirectory(physics)
# Audio backends are selected through retronomicon-audio at the workspace level.
