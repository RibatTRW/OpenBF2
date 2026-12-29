# OpenBF2 in Blood

**An unofficial port of [OpenBF2](https://github.com/B2BF/OpenBF2) to
[Blood](https://github.com/anomalyco/blood).** The client is in Blood. The server and the bots are
still in C++.

**[Progress: what you can play, what merged and what comes next](PROGRESS.md)**

| Part of a running match | Language | Lines of source | Share |
|---|---|---|---|
| Client | Blood | 21,636 | 3% |
| Server and bots | C++ | 690,161 | 97% |

Part of the Blood code is not used by the game yet.

**You bring your own game files.** This repository holds none. This project is not connected with EA,
B2BF, kr4uzi or Project Reality. **AI agents write much of the code.**

It is early. The Blood client plays Project Reality maps, Gaza unless you name another, on foot against
bots, on Linux x86-64. Vehicles only stand where the map puts them. It does not yet match OpenBF2's own
C++ client: tracers and the marks that hits leave are not drawn, for example.
[Its guide](blood/apps/play/README.md) says how to build, start and play it.

<details>
<summary>How the shares were measured</summary>

Counted on December 29, 2026, as lines of this repository's own source, third-party code left out:

- Blood: the `.blood` files of the `play` program and of the packages it builds with, tests and check programs left out.
- C++: every file of this repository that the preprocessor opens to build `bf2`, `libaidll.so` and
  `libdice_py.so` with the `linux-x64` preset, headers included.

A line count says how much source each side has, not how much of the game it covers.

</details>

The code is under the [GNU GPL 3.0](LICENSE), like OpenBF2. Blood's MIT notice is in
[THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).

---

What follows is OpenBF2's own README.

# OpenBF2

OpenBF2 reconstructs the Battlefield 2 1.50 engine from the shipped Windows and Linux
binaries. The goal is a stable & secure dedicated server, modern client(that works on modern operating systems) and proper editor.
It should be indistinguishable from retail and provide all the features retail did.

This is an independent reconstruction in progress. Parts of the engine remain incomplete;
successful compilation or a diagnostic executable does not establish a playable game.

Windows packages ship the x64 client only, so they cannot join PunkBuster servers.
The plain `openbf2-windows.zip` also contains the x86 server and editor, but omits
64-bit `d3dx9_25.dll`, which the client needs to start. Use the Windows installer
to supply it, or provide the DLL separately. See [packages and setup](docs/ci-releases.md#release-assets).

## Change of approach (December 2026)

The reconstruction is changing its method.

Until now each original function was read from the shipped programs and rewritten as modern C++,
and its behaviour was then compared with the original by inspection. That produced source for
almost all of the server and bot code and most of the client, but confirming equal behaviour
this way is too slow for the tens of thousands of functions that remain.

From here on the aim is a matching reconstruction: source that the original toolchains compile
to the same bytes as the shipped programs.

- Linux dedicated server and bot library: GCC 3.3.6 (Ubuntu package 3.3.6-15ubuntu4) for nearly all
  files and GCC 4.2.4 (Ubuntu 8.04) for a few, 32-bit x86.
- Windows client, dedicated server and libraries: Microsoft Visual C++ .NET 2003 (compiler 13.10).

A function counts as done when its compiled bytes equal the original's. The comparison is
mechanical.

The current tree stays buildable, and releases keep coming from it until matched source replaces
it part by part. The workflow will be described in the development guide before contributions in
the new form are asked for. Fixes to the current tree remain welcome.

## Start here

- [Getting started](docs/getting-started.md): toolchains, build targets, and runtime setup.
- [Engine architecture](docs/architecture.md): image boundaries, source layout, and lifecycle.
- [Development guide](docs/development.md): recovery evidence, code conventions, and validation.
- [Documentation index](docs/README.md): public engineering guides and contribution workflow.
- [Reconstruction progress](docs/progress.md): generated function inventories and client review coverage.

## Contributing

Make sure to name precisely which retail gap your PR fills. If this is an extension on top
of retail make sure to link the issue in which this was discussed.

Read [AGENTS.md](AGENTS.md) before changing the tree; it contains the repository's working
rules and validation requirements. Reconstructed code defaults to the observed engine behavior;
record uncertain boundaries and validate the image you changed. Keep concise contracts and
important quirks beside the code. Engineering guides live under [docs](docs/README.md).

Non-retail fixes, improvements and features are welcome only when a linked issue already
contains discussion of the proposed approach before implementation begins. This includes
editor-only work. AI may assist with these changes. Link the issue in the change description
or documentation, and in source comments where needed to explain an intentional departure.
Clearly distinguish the new behavior from recovered code.

Fixes of incorrect retail behavior are the exception. A client fix, or a server fix that stays
backwards compatible for retail clients, needs no separate issue: list it in
[docs/retail-fixes.md](docs/retail-fixes.md) in the same PR.

Agents working on recovered engine implementations must have IDA or Ghidra connected and
accessible with the relevant original Battlefield 2 1.50 binaries loaded. If the tool or
required evidence is missing, stop that recovery work rather than guess. Intentional changes
can follow the issue-discussed design, with original-binary verification where needed for
affected behavior and compatibility contracts.

Agents must not create or submit pull requests or reply to reviewer questions. The human
author must fully understand every submitted code change, its evidence and its validation.
The human submits the pull request, answers review questions and takes responsibility for
the contribution. See the [development guide](docs/development.md) for the full workflow.
