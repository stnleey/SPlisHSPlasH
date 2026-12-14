# CMake Options

This page should give you a short overview over the CMake options of SPlisHSPlasH.

## USE_DOUBLE_PRECISION

If this flag is enabled, then all computations with floating point values are performed using double precision (double). Otherwise single precision (float) is used.

## USE_AVX

SPlishSPlasH supports the usage of AVX (Advanced Vector Extensions) which is an extension of modern CPUs to perform a single instruction on multiple data. The extension allows to perform eight floating point operations in parallel. Enabling AVX significantly improves the performance of the simulator. Currently, the following methods have AVS support: 

* DFSPH 
* the micropolar vorticity model
* the standard viscosity model
* the viscosity model of Weiler et al.

## USE_OpenMP

Enable the OpenMP parallelization which lets the simulation run in parallel on all available cores of the CPU. 

## USE_GPU_NEIGHBORHOOD_SEARCH

As default SPlisHSPlasH uses [CompactNSearch ](https://github.com/InteractiveComputerGraphics/CompactNSearch) as neighborhood search which performs all operations on the CPU. However, with this flag you can switch to [cuNSearch ](https://github.com/InteractiveComputerGraphics/cuNSearch) which is our GPU neighborhood search. In case you want to use the GPU method, you have to install Cuda.

## NeighborhoodSearch

Choose the neighborhood search: CompactNSearch (default), cuNSearch, TreeNSearch or [cheesemap](https://github.com/ruben-laso/cheesemap). Note that cheesemap is licensed under the AGPL.

The versions of CompactNSearch and cheesemap can be changed with `COMPACTNSEARCH_GIT_REPOSITORY`, `COMPACTNSEARCH_GIT_TAG`, `CHEESEMAP_GIT_REPOSITORY` and `CHEESEMAP_GIT_TAG`.

## COMPACTNSEARCH_USE_AVX2

Use the AVX2 version of the distance test in CompactNSearch (only in single precision, not on macOS). Otherwise the scalar version is used.
*Default:On*

## COMPACTNSEARCH_HASH_MAP

The hash map of CompactNSearch: `std` (`std::unordered_map`), `absl` (`absl::flat_hash_map`) or `ankerl` (`ankerl::unordered_dense::map`). The flat hash maps need a version of CompactNSearch which supports them (see `COMPACTNSEARCH_GIT_REPOSITORY` and `COMPACTNSEARCH_GIT_TAG`), and Abseil or unordered_dense must be installed. If CMake does not find them, set `absl_DIR` or `unordered_dense_DIR` to the folder with their CMake files, e.g. `<prefix>/lib/cmake/absl`.
*Default:std*

## TARGET_CPU

The CPU for which the code is optimized, i.e. the value of the compiler option `-march` (`-mcpu` on ARM). Set this if the code is built on another machine than it runs on, e.g. `-DTARGET_CPU=znver1`. This requires CMake 3.15 or newer.
*Default:native*

## USE_GUI

Build the simulator and the tools with the graphical user interface. If this flag is disabled, OpenGL and X11 are not required, the simulator always runs without GUI, and the PartioViewer and the Python bindings are not built.
*Default:On*

## USE_IMGUI

We just reimplemented the GUI using [imgui](https://github.com/ocornut/imgui) instead of [AntTweakBar](http://anttweakbar.sourceforge.net). If you want to try out the new GUI, enable this flag. 

## USE_PYTHON_BINDINGS

Generate a shared library object which can be imported into python scripts and exposes C++ functionality to the python interpreter.
*Default:On*
*Options:<On|Off>*

## USE_DEBUG_TOOLS

Adds a debug tools tab to the graphical user interface which allows to  generate additional particle data for debugging. Note that generating the additional data will slightly decrease the performance of the simulation.