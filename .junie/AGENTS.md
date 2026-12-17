# AGENTS.md

## Quick Start
    1. Configure: `cmake -B ai-debug-build -DCMAKE_BUILD_TYPE=Debug -G Ninja`
    2. Build: `ninja -C ai-debug-build`
    3. Run: `./ai-debug-build/xPlay`

## Setup commands
    - All commands are executed in the root directory of the project. All build artifacts should be in the `ai-debug-build` folder or its subfolders.
    - Prerequisite for Build is Configure. Any change to `CMakeLists.txt` (or to files it includes) requires a new Configure.
    - Configure: `cmake -B ai-debug-build -DCMAKE_BUILD_TYPE=Debug -G Ninja`
        - `CMAKE_BUILD_TYPE=Debug` is required here: without it CMakeLists.txt defaults to `Release`.
    - Build: `ninja -C ai-debug-build`
    - Clean: `ninja -C ai-debug-build clean`
    - Re-configure (after touching CMakeLists.txt or adding/removing sources): `cmake -B ai-debug-build` (no need to delete the build folder).
    - Install (optional): `ninja -C ai-debug-build install` (installs the `xPlay` binary to `CMAKE_INSTALL_BINDIR`).

### Build options
    - `-DUSE_STREAMING=ON` (default `ON`) – enables the streaming view.
    - `-DUSE_TESTS=OFF` (default `OFF`) – when `ON`, CMake builds the Qt Test executable `test_xPlay` (from `tests/`) *instead of* the `xPlay` application:
        - Configure: `cmake -B ai-debug-build -DCMAKE_BUILD_TYPE=Debug -G Ninja -DUSE_TESTS=ON`
        - Build: `ninja -C ai-debug-build`
        - Run tests: `cd tests && ../ai-debug-build/test_xPlay` (Qt Test binary; supports `-o`, `-lg`, etc.).
            The tests use relative paths (`../tests/input/...`), so they must be run from the `tests` directory.

## General Rules
    - Before a change is completed the project must be compiled in full meaning that a clean has to be performed before the build. Only if this build is 
      successfull the change could be considered completed. The full compilation must not contain any errors. If CMakeLists.txt was modified then a 
      reconfigure before the build is mandatory.
    - Operations that are read-only and stay within the project folders are allowed by default. This also includes the use of /dev/null to redirect
      output.
    - Always use safe edit tools (search and replace based editing) to modify project files. Do not use line-number based commands such as sed for
      edits, because their results depend on line numbers and content stability.


## Pre-Commit Build Verification
    Before submitting any change:
    1. Run `ninja -C ai-debug-build clean`
    2. Run `ninja -C ai-debug-build`
    3. Verify the build succeeds without errors


## Refactoring Strategy
    ### Replacing Classes
    Refactoring that replaces one or more classes in a working codebase is inherently complex. The following strategy structures this process:
    
    **Key Challenges:**
        - The interface of existing classes is integrated with the rest of the project. Changes to the interface can trigger significant
          changes throughout the codebase. Interface changes should be classified as:
          - **Required**: Essential for the refactoring
          - **Suggested**: Improvements to readability or complexity (can be deferred)
          - **Nice to have**: Optional improvements for follow-up work

        - Original sources must be preserved as a reference throughout the refactoring. This provides a reliable source of truth for
          both functionality and interface behavior.
    
    **Strategy:**
        1. **Plan the interface**: Define the new class structure and interfaces. Consider the consequences of interface changes to the remaining
           code base of the project. Present the proposed changes in a table that compares the old class structure and interface to the new
           class structure and interface. Changes in the access (private, protected, public) to member variables or functions have to be
           highlighted. Iterate with the user by incorporating suggestions until approved before proceeding. This step is a planning only step with
           no code changes.
        2. **Establish the structure**: Create the new class structure that compiles and links. The focus is on getting the interface
           framework in place, not the functionality. This provides a working foundation before adding complexity.
        3. **Add functionality**: Analyze the functionality of the original classes and break up the necessary changes into smaller chunks.
           These chunks should be grouped based on the dependencies of the functionality with other interface functions. Find chunks that depend only on functionality 
           within the chunk itself or other chunks. Iterate over these chunks of functionality, starting with the fewest dependencies until the
           the actual functionality of the original classes is achieved. Use the preserved original source as reference. Compile incrementally 
           to minimize debugging complexity.
    
    **Iteration:**
        - Go back to earlier steps if issues arise. Explain the reasoning for any regression to the user.

    **Status Update:**
        - In order to keep the user informed display a compact status update at the end of each strategy step (or at least every few tool calls during long
          steps) that shows the current strategy step you are working in, what you are currently working on, and the build status.
        - Use these status updates to determine if the refactoring process is stuck in an unproductive loop (e.g., the same error after three correction
          attempts). Consider alternative solutions or ask the user if stuck in order to break the loop.
    
    Notes: We refer to the General Rules for the definition of "compiles successfully".


## Transformation Session Mode

A *transformation session* is an explicitly declared working mode for code
transformations where iterative changes are made. It is entered and left
only by explicit user command.

### Starting a transformation session
    - Start command: `transformation-session start` (or the user says
      "start a transformation session").
    - While the session is active, the following rules are RELAXED:
        - Compilation errors are acceptable during the session. Do not treat
          them as failures; summarize them for the user instead.
        - Code duplication is acceptable (e.g. functionality copied from a
          base class into derived classes as part of a planned split).
        - The clean build requirement of the General Rules does not apply
          within the session; changes are accepted based on the user's review.
    - While the session is active, all other rules still apply (code style,
      naming, no legacy build folders, no editing generated files, etc.).

### Ending a transformation session
    - End command: `transformation-session end` (or the user says
      "end the transformation session").
    - On ending, ALL rules apply again and the cleanup must be performed:
        1. Remove any temporary/scratch files created for the session.
        2. Resolve all compilation errors: run
           `cmake -B ai-debug-build -DCMAKE_BUILD_TYPE=Debug -G Ninja`
           (if needed), then `ninja -C ai-debug-build clean`, then
           `ninja -C ai-debug-build`.
        3. The build must succeed without any errors.
        4. Confirm with the user, explicitly asking: "Was the proper cleanup
           performed and is the project ready to leave the transformation
           session?" Only leave the mode after the user confirms.
    - Until the user confirms the cleanup, remain in transformation mode.


<!--
    A refactoring that includes replacing one ore more classes in a project can be complicated and challenging. The following
    strategy is supposed to structure this process. The potential issues can include
    - The interface of the currently used classes is integrated with the rest of the project. Any changes to the interface can trigger
      a significant amount of changes to the remainder of the project. Changes to the interface should be classified if they are required
      for the refactoring, strongly suggested (maybe to increase readability or complexity) or nice to have (not really necessary). Strongly
      suggested and nice to have changes could addressed in a followup change in order to reduce the complexity.
    - When refactoring classes it is important to keep in mind that the original sources worked. They can always be used as a reference on how
      the code was functioning before the refactoring as a reference. It is therefore important to save the original source files by creating a
      a temporary directory (properly named) and copy the source files into this directory. The copy of the files will not changed, it can be used
      as a reference. This (before refactoring) copy can be deleted after the refactoring was successful, confirmed by the user.

    ### Refactoring steps
        1. Plan the refactoring. Show the new proposed classes and interfaces. Iterate with the used until the new classes and interfaces 
           are approved by the user. Ask the user for suggestions or improvement ideas if he does not approve. Approval is essential in order to
           move to the next step.
    
        2. In order to reduce the complexity of the refactoring you start building a bare templates of the new class structure initially ignoring 
           the functionality that original classes provided. The new interface should be complete using mockup functions. The initial focus is on 
           getting this bare template of the new class and interface structure to compile and link. It it clear that the functionality of the project 
           is not provided at this stage. Do not proceed to the next step before the project compiles successfully. Inform the user that step 2 was 
           successfully completed by providing the corresponding logs. If necessary go back to step 1 to in order to improve on the new classes and
           interface structure. Explain to the user the reasoning for going back.

        3. Having a working bare template structure you now add the missing functionality of the original classes and interface. The copy of the original
           files can now be uses as a reference if necessary. The refactoring is complete if the new classes and interface contains the functionality of 
           the original classes and the project compiles successfully. The functionality can be added step by step. It may make sense to compile the project
           in between these steps in order to minimize the set of code changes that potentially causes a compilation error. If necessary you can always go
           back to step 2 or 1 if necessary. Explain to the user the reasoning for going back.

        Notes: We refer to the General Rules for the definition of compiles successfully. 
-->


## Intended functionality
    ### Music library scanning
    - **Purpose**: Scan the music files that comprise the music library (on startup, when the library configuration changes,
      and when the user triggers a rescan from the options menu). The files in the music library are
      organized as follows: "<artist name>/<album name>/<track number> <track title>.<extension>", where <artist name> and 
      <album name> are directories and "<track number> <track title>.<extension>" the actual music file name. The important
      information can be directly derived from the directories and files without the need to scan for meta-data within the music
      file. Track order is derived from the file name order; the scanner does not parse the track number out of the name.
      Only files with an extension in the configured "music library extensions" list are accepted.
    - **Intended behavior**:
      1. In the first part of scanning the general <artist name>/<album name> structure is scanned without checking any music file.
         This reduces the startup time of the UI. The actual tracks are scanned if a artist and album combination is selected.
      2. The second part continues the scanning of the music files in every artist/album combination found in the first scanning
         part. This allows us to cache every music file and speed up the music file access if the scanning is complete.
         This part is only executed for a local music library. For a remote music library the tracks are retrieved lazily
         when an artist and album combination is selected.
      3. Artists without albums are removed from the library. If no artist is found at all a scanning error is reported to the UI.
      4. The scanning runs in a background thread and can be interrupted by the user. A interruption clears the in-progress
         result.
        
<!--
    - Describe the intended behavior of key features here so that changes can be validated against them. Use one sub-section per feature.
    - Template (copy and fill in per feature, e.g. "Library scanning"):
        ### <Feature name> (e.g. Library scanning)
        - **Purpose**: <what the feature does and for whom>
        - **Entry points**: <menu items / user actions / code entry points, e.g. "Menu → Rescan Library", `xMusicLibrary::scanLibrary()`>
        - **Intended behavior**: <step-by-step description of what should happen, including edge cases and error handling>
            1. <step 1>
            2. <step 2>
        - **Success criteria / observable results**: <how to tell it works, e.g. new tracks appear in `xPlay.db`, dialog shows progress>
        - **Known limitations / out of scope**: <anything intentionally not covered>
    - Examples to fill in:
        - Library scanning (music / movie)
        - Database checks (e.g. "Check Database" menu entry)
        - Playback (music / movie / streaming)
        - Configuration dialog behavior
-->

## Project setup
    - Ignore any files in the `SAVE` subdirectory. It contains currently unused and out-of-date code. Do not use any of these files as a reference. 
    - `xPlayerConfig.h` is generated from `xPlayerConfig.h.in` at Configure time; do not edit it manually.
    - Legacy build folders (`BUILD`, `cmake-build-debug`, `cmake-build-release`, …) are leftovers from other setups; use only `ai-debug-build`.

## What to Avoid
    - ❌ Don't use legacy build folders (`BUILD`, `cmake-build-debug`, `cmake-build-release`)
    - ❌ Don't edit `xPlayerConfig.h` directly (it's auto-generated from `xPlayerConfig.h.in`)
    - ❌ Don't use code from the `SAVE` subdirectory (outdated/unused)
    - ❌ Don't skip the clean build before committing a change
    - ❌ Don't leave a transformation session without user-confirmed cleanup (see Transformation Session Mode)

## Common Issues
    - **CMake cache problems**: If you get configuration errors, try removing the `ai-debug-build` folder entirely and re-run Configure.
    - **Missing dependencies**: Check that Qt6 and required libraries are installed.
