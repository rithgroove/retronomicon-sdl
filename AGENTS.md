# Repository Guidelines

## Project Structure & Module Organization

`retronomicon-sdl` implements windows, rendering, textures, font assets and raw input in `src/`, with public headers in `include/retronomicon/`. SDL2 and SDL2_ttf live in `external/`. Audio belongs to `retronomicon-audio`.

## Build, Test, and Development Commands

From the workspace root, configure with `cmake -S . -B build-sdl -DRETRONOMICON_GRAPHICS_BACKEND=SDL`. Build with `cmake --build build-sdl --target retronomicon-sdl graphics-verification` and run `./build-sdl/bin/graphics-verification` with a display.

## Coding Style & Naming Conventions

Use C++17 to match the Retronomicon workspace. Keep backend-specific names explicit, for example `sdl_renderer.h` or `sdl_texture_loader.cpp`. Use PascalCase for types and lower camelCase for functions and variables. Avoid leaking SDL-specific types into engine-facing interfaces unless the API is intentionally backend-specific.

## Testing Guidelines

Add tests with the same Catch2 approach used by the base engine when logic can be tested without a display. For rendering or window behavior, include a small sandbox/manual verification path and document platform assumptions.

## Commit & Pull Request Guidelines

Use concise imperative commit messages such as `add sdl renderer interface` or `wire sdl texture loading`. PRs should state whether changes affect public engine abstractions, list build commands run, and include screenshots for rendering changes.
