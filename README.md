# cubiomes-cpp

This project is based on cubiomes from https://github.com/Cubitect/cubiomes.

This repository keeps the original biome and structure generation core, adds a modern C++ finder layer, and provides a command line tool for route planning and structure search.

## Main features

- Overworld biome route planning from spawn
- Parallel nearest structure, pair, and quad search
- Command line query tool for biome, spawn, route, and structure inspection
- C API compatibility for the core generator and finder entry points
- CMake build with unit tests based on GoogleTest

## Build

Requirements:

- CMake 3.20 or newer
- A C++20 compiler

Configure and build:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

Main targets:

- `cubiomes`
- `cubiomes_static`
- `cubiomes_query`
- `cubiomes_biome_route_test`
- `cubiomes_structure_search_test`

## Run tests

```bash
ctest --test-dir build -C Release --output-on-failure
```

For single-config generators such as Ninja, `-C Release` is not needed.

## Query tool

The CLI executable is `cubiomes_query`.

Examples:

```bash
cubiomes_query route plan --seed 0 --mc 1.21.3 --max-cr 600
cubiomes_query struct pairs --seed 12345 --mc 1.21.3 --struct Monument --topk 8
cubiomes_query biome at --seed 12345 --mc 1.21.3 --x 0 --y 64 --z 0
```

Use `--help` on any command for more options.

## Notes

- The route planner uses a fast non-exact path for large biome sets and keeps exact search for small cases.
- Mountain and underground biomes are handled separately to reduce the cost of large route scans.
- GitHub Actions builds release artifacts on tags and manual dispatch, and runs tests on push and pull request.

## Upstream License Notice

This project includes portions derived from cubiomes
(https://github.com/Cubitect/cubiomes), which is also licensed under the
MIT License:

```
MIT License

Copyright (c) 2020 Cubitect

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```
