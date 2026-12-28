# window

The Blood client's window: SDL3, OpenGL 3.3 core, keyboard and mouse, meshes, shaders, textures, 2D
drawing and saved frames. Written for Blood 0.0.25. It links against SDL3, `libOpenGL` (GLVND) and zlib,
and has been built and run on Linux x86-64 only.

## Use it from a program

In the program's `package.blood` (packages under `pkg/` do not depend on each other; only programs and
`pkg/scene` join them):

```
Dep { name: "window", source: .Path { path: "../../pkg/window" }, allow_ffi: true }
```

Functions that touch the window say `needs { window.Gfx }`; `main` supplies it with
`provide { window.Gfx } { ... }`.

```
let screen = window.open(window.Config { title: "Example", width: 960, height: 600 })?
let input = window.Input.new()
let clock = window.Clock.new()
loop (running: bool = true) {
    if !running { break }
    window.poll(mut input)
    clock.tick()
    let frame = screen.begin_frame(0.25, 0.5, 0.75)?
    // draw here
    screen.swap()?
    continue(!input.quit)
}
window.close(move screen)?
```

| Part | What it offers |
| --- | --- |
| Window | `open`, `close`, any size, full screen, `set_size`, `set_fullscreen`, `sync`, `pixel_size`, `window_size`, `Size.is_empty`, `gl_description` |
| Frame | `begin_frame`, `swap`, `Clock` (`dt`, `fps`, `longest`, `seconds`) |
| Input | `poll`, `poll_recording`; `down`, `went_down`, `went_up`, `button`, `button_clicked`; `dx`, `dy`, `wheel`; `set_mouse_capture` |
| Geometry | `mesh`, `draw`, `free_mesh` |
| Shaders | `program`, `free_program`, `Program.location`, `set_i32`, `set_f32`, `set_vec2`, `set_vec3`, `set_vec4`, `set_mat4` |
| State | `set_depth`, `set_blend` (alpha or additive), `set_cull` |
| Textures | `texture` (bc1, bc2, bc3, rgba8 with mips), `bind_texture`, `Texture.set_sampling`, `free_texture` |
| 2D | `Draw2d`: `rect`, `quad`, `text` (8x8 font), `flush`, `Draw2d.free` |
| Capture | `read_frame`, `save_png`, `save_raw` |

Shapes:

- A mesh takes interleaved f32 vertices, a list of component counts such as `[3, 3, 2]` and u32 indices.
  Attribute `n` of the list is the shader input `location = n`.
- A matrix is 16 f32 in the C++ engine's row-vector order, uploaded as it is: the shader multiplies
  `matrix * position`.
- A texture takes each mip level's offset in the data, largest first. Row 0 is `v = 0`, so DDS data and
  Direct3D coordinates need no flip.
- `pixel_size` is the drawable; on a scaled display it is larger than the window size. 2D coordinates are
  drawable pixels from the top left.
- A minimised window can have a width or height of 0 (`Size.is_empty`). `Draw2d.flush` then drops its quads,
  and `read_frame` and `save_png` fail with the reason.
- A step that fails frees what it had made. Free meshes, programs, textures and `Draw2d` before `close`,
  which also ends the OpenGL context they live in.
- Every failed SDL, OpenGL or zlib call is a `window.Error` with the call's name in `call`.

## Test program

From `blood/`:

```
blood build window.check.main -o ~/window-check
~/window-check
```

It opens a yard with a checkerboard floor, three crates, four test squares and text. WASD walks and Shift
runs; a click captures the mouse to look around; Tab releases it; F11 switches full screen; P saves
`frame.png` and `frame.raw`; Esc quits. It prints the keys, clicks, wheel and mouse motion it reads.

Options: `--width N`, `--height N`, `--fullscreen`, `--capture`, `--seconds N` (quit after N seconds),
`--out DIR` (where frames are saved), `--record FILE` (writes the window and input events it received,
128 bytes each).

## Checks

```
blood check
blood test
~/window-check --check --out ~/window-frames
```

`--check` draws for half a second, saves the frame and compares 10 pixels with values worked out from
what the scene draws: BC1, the depth test, BC2 and BC3 alpha over the clear colour, the clear colour, a
2D rectangle, two pixels of a text glyph and the textured floor. It exits 0 when all are right, 1 when a
pixel is wrong and 2 when a call or an option fails.

`--damage NAME` breaks one input, to show the check catches it:

| NAME | Expected result |
| --- | --- |
| `colour` | 2 pixels wrong, exit 1 |
| `depth` | 1 pixel wrong, exit 1 |
| `short-texture` | `window.texture` refuses the data, exit 2 |
| `index` | `window.mesh` refuses the index, exit 2 |
| `shader` | `glCompileShader(fragment)` reports the compiler's message, exit 2 |
| `gl` | `glActiveTexture` reports `GL_INVALID_ENUM`, exit 2 |

The check needs a display. `blood test` needs none.
