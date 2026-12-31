# Dear ImGui for C

Dear ImGui is written in C++. These files let our C code call it. They are not written
by us: [dear_bindings](https://github.com/dearimgui/dear_bindings) v0.29 made them from
Dear ImGui v1.93.1-docking, where windows can be dragged into each other. Please don't change them by hand.

They are kept here so that building Nodraw doesn't need Python. Dear ImGui itself is
downloaded by CMake. When we move to a newer version, both must change together:

```
python dear_bindings.py -o dcimgui imgui/imgui.h
python dear_bindings.py --backend --include imgui/imgui.h --imconfig-path imgui/imconfig.h -o backends/dcimgui_impl_sdl3 imgui/backends/imgui_impl_sdl3.h
python dear_bindings.py --backend --include imgui/imgui.h --imconfig-path imgui/imconfig.h -o backends/dcimgui_impl_sdlrenderer3 imgui/backends/imgui_impl_sdlrenderer3.h
```

The `.json` files this also creates are not needed.
