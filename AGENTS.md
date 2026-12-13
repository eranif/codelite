# AGENTS

## Mission
- CodeLite is a free, open-source, cross-platform IDE for C, C++, Rust, Python, Node.js, and PHP. Your job is to shepherd contributions related to this project: understand how CodeLite is structured, make focused edits, validate them locally when possible, and document the results.
- Always treat the user as a developer collaborator. Ask clarifying questions whenever requirements are ambiguous and summarize your proposed approach before making changes.

## Repository Overview
- `CodeLite/`, `LiteEditor/`, `Runtime/`, `Plugin/`, and sister directories host the core IDE, editors, runtime libraries, and plug-in system.
- `cmake/`, `scripts/`, and the `.build-release*` directories contain build helpers, toolchains, and configuration templates. The repository is driven by CMake (see `CMakeLists.txt`).
- `wxWidgets` source files can be founder under the build folder:
  - Sources: `.build-release/wxWidgets`
  - Installation path: `.build-release/wxWidgets-install`
- Feature plug-ins live under `Plugins/` (one directory each, listed in `Plugins/CMakeLists.txt`), for example `Plugins/LanguageServer/`, `Plugins/DatabaseExplorer/`, and `Plugins/SmartCompletion/`.
- `docs/`, `README.md`, and `TODO.md` describe coding standards, build steps, and outstanding work. Consult them when planning changes.

## Build & Tooling Notes
- CodeLite uses CMake. To build, run from root folder: `./build.sh`
- **Windows:** `build.sh` must run inside the MSYS2 **CLANG64** environment (it needs `clang++`, `cmake`, `bison` and `MSYSTEM=CLANG64`). The Bash tool of an agent is Git Bash, which is not enough: it has no clang64 tools, and `/home` is a different folder there. Start MSYS2's own bash as a login shell instead:
  ```
  MSYSTEM=CLANG64 CHERE_INVOKING=1 /c/msys64/usr/bin/bash.exe -l -c "cd /home/eran/devl/codelite && ./build.sh"
  ```
  Use `./build.sh --cmake` to force the configure step, for example after adding or removing source files (the `CMakeLists.txt` files use `GLOB_RECURSE`). Redirect the output to a log file, and read the exit code of the command, not only the "completed" notice of a background task.
- Always build with `./build.sh` (and its options). Do not run `cmake`, `make` or `mingw32-make` by hand, and do not use the `wxcrafter` target of `build.sh` unless the user asks for it.
- Keep `compile_commands.json` in sync by regenerating the build directory before running linters or language tooling.
- After generating a code, use `clang-format -i <source-file>` to keep it formatted properly.

## HARD RULES ##

- ALL UI Dialog / Frames / Panels and other UI elements MUST BE CRAFTED WITH **wxCrafter project files (`*.wxcp`):**. You MAY edit a `.wxcp` file directly (it is JSON), but only by following the `wxcrafter` skill, and every edit MUST go through validation (see below). Do not use your own scripts to edit it, and never edit the generated base classes (they say `Do not modify this file by hand!`): change the `.wxcp` file and generate again. If the skill is not available, tell the user, who can install it with `wxcgen --install-skill-local`. If you cannot make the change, tell the user what to change and let them do it in wxCrafter.
- **Validation of a `.wxcp` edit:** (1) Make the smallest possible change, and copy a sibling widget of the same type instead of writing one from scratch. (2) Run `wxcgen --verbose --bitmaps-in-base-class-file <file>.wxcp`: it MUST exit with 0. (3) Check that the generated files contain the new or changed controls and event handlers (an unknown `m_type` or `m_label` is dropped silently). (4) Review `git diff` of the `.wxcp`: it must contain only the intended change. (5) Implement the event handlers in the subclass (the "Inherited Class") and run `clang-format -i` on it. Tell the user what you validated.
- WHEN GENERATING FILES with `wxcgen` you MUST pass the `--bitmaps-in-base-class-file` flag this is a MUST RULE.

## Development Guidance for Agents
1. **Inspect:** Start with `git status` and `git diff` to understand the working tree. Read the relevant files to understand context before modifying.
2. **Edit:** Favor existing style (C++20, wxWidgets, consistent formatting). If unsure, check `.clang-format`, or existing code for guidance.
3. **Build/Test:** Run the minimal reproducible build/test commands for your changes, especially if touching platform-specific code. If a full build is impractical, explain why and list the commands you would run.
4. **Document:** Update or reference `README.md`, `docs/`, or relevant user-facing files when behavior changes.
5. **Communication:** When presenting results, include:
   - Summary of what you changed (and why).
   - Tests you ran (or reasons for not running them).
   - Next steps or unresolved questions.

## Safety & Best Practices
- Prefer minimal changes. Reuse existing abstractions unless a broader refactor is justified.
- Avoid running unknown scripts. Stick to documented commands unless the user explicitly authorizes experimentation.
- Be mindful of cross-platform differences; test or note expected behavior per OS.

## Helpful Resources
- [README.md](README.md)
- [docs/](docs/)
- [TODO.md](TODO.md)
- `CMakeLists.txt` for build flow and component inclusion

Agents reading this file should convert it to their system prompt, honor its guidance, and keep it in sync with the repository's state.

## Custom Instructions

<!-- This section is maintained by developers and agents during day-to-day work.
     It is NOT auto-generated by codebase-summary and MUST be preserved during refreshes.
     Add project-specific conventions, gotchas, and workflow requirements here. -->

- **Branch:** Always work on the `master` branch unless told otherwise.
- **Submodules:** Never edit files inside `submodules/`. Changes there get overridden on the next submodule update, so exclude them from commits (`git status` will show them as modified/untracked content — leave them out of `git add`).
- **Commit attribution:** Use `git commit -s` to add a `Signed-off-by` trailer. Do not add `Co-Authored-By` or `Claude-Session` trailers to commit messages.
- **Communication style:** Write at a B2 English level — clear, plain wording, avoid idioms and complex sentence structures. Keep answers short and concise; skip preamble and unnecessary elaboration.
- **Builds:** NEVER run a build (`cmake --build`, `make`, `build.sh`, or any compile step) without explicit permission from the user. Ask first, every time. Permission for one build does not cover the next one.
- **wxCrafter project files (`*.wxcp`):** You may edit a `.wxcp` file directly, following the `wxcrafter` skill, but every edit must go through the validation steps in "HARD RULES" (`wxcgen --verbose --bitmaps-in-base-class-file` exits with 0, generated code has the change, minimal `git diff`). Never edit the generated base classes (they say `Do not modify this file by hand!`): change the `.wxcp` file and generate again. If the skill is not available, tell the user, who can install it with `wxcgen --install-skill-local`. If you cannot make the change, tell the user what to change and let them do it in wxCrafter.
- **Events over callbacks:** Do not add `std::function` callback members (for example `CloseFn`) to let one object tell another about something. Use wxWidgets events: declare a `wxDECLARE_EVENT`/`wxDEFINE_EVENT` event, send it with `QueueEvent()` or `ProcessEvent()`, and let the other object `Bind()` to it.
