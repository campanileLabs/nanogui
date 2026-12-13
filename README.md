# NanoGUI: Metal and Vulkan

Two separate NanoGUI libraries in one repo with one entry point. They have
different APIs and do not share widget code, so code written for one does not
build against the other.

| Folder        | Backend | Build dir       |
|---------------|---------|-----------------|
| `metal/`      | Metal   | `build-metal/`  |
| `vulkan/`     | Vulkan  | `build-vulkan/` |

## Build

Run from this folder:

```bash
cmake --preset metal && cmake --build --preset metal
```

```bash
cmake --preset vulkan && cmake --build --preset vulkan
```

The library, examples and icons are written to `<build dir>/bin/`. Run examples
from inside that folder so they find `icons/`.

## Notes

- **Metal shaders** are compiled at runtime. To precompile them, install the
  toolchain (`xcodebuild -downloadComponent MetalToolchain`) and configure with
  `-DNANOGUI_SKIP_METAL_SHADER_PRECOMPILATION=OFF`.
- **Python bindings** are off. Enable with `-DNANOGUI_BUILD_PYTHON=ON`
  (the Metal bindings need Python 3.10 or newer).
- **Vulkan** needs a Vulkan loader, MoltenVK and GLFW 3.3+ from Homebrew. If two
  MoltenVK copies are installed you get an `implemented in both` warning; pin one
  with
  `VK_DRIVER_FILES=/opt/homebrew/etc/vulkan/icd.d/MoltenVK_icd.json`.
