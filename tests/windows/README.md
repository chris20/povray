# Tests of the Windows GUI's logic

`povwintests` is a console program that checks the parts of POV-Ray for Windows' GUI that need no window: DPI arithmetic, the tab model, render window placement, the editor's settings, keys and macros, colour and HDR arithmetic, the choice of home, documents and settings folder. Its project, `windows\vs2015\povwintests.vcxproj`, compiles the product sources it tests itself, with the settings `povray.vcxproj` gives them: all of the editor (`windows\cmedit\*.cpp`), `pvdpi.cpp`, `pvhdr.cpp` and `pvplaces.cpp`. It links the `scintilla` and `lexilla` static libraries as the GUI does (they are built first if missing) and none of the GUI's own objects. The few host functions the editor calls come from `hoststubs.cpp`. The project is in `povray.sln`; nothing depends on it.

## Build and run

- Visual Studio: build the `povwintests` project, or the whole solution.
- Command line: `msbuild windows\vs2015\povwintests.vcxproj /p:Configuration=Release /p:Platform=x64 /p:SolutionDir=<repository>\windows\vs2015\` (add `/p:PlatformToolset=v143` for Visual Studio 2022).
- Run `windows\vs2015\bin64\povwintests64.exe` (Win32: `bin32\povwintests32.exe`; Debug builds end in `d`). With no arguments it runs every group; group names as arguments run only those; `--list` lists the groups.
- Output: a `FAIL file(line): ...` block for each failed check (with both values and the context), one line per group, and last `RESULT n of m checks failed`. The exit code is 1 if any check failed, else 0.

## Adding a test file

1. Create `tests\windows\test_<area>.cpp` with the licence header the other files carry. Include the product headers (as the product source does, for example `cmedit/cmedit.h` and `cmedit/cscintilla.h` before another cmedit header), then `"check.h"`.
2. Write groups. Each registers itself before `main` runs; no shared file lists them:

   ```cpp
   TEST_GROUP (AreaSomething)        // a C++ identifier, unique in the whole program
   {
     CHECK_CONTEXT ("case %d", i) ;  // printed with any failure until changed
     CHECK (condition) ;
     CHECK_EQ (actual, expected) ;   // C strings compare by content
     CHECK_NEAR (actual, expected, tolerance) ;
   }
   ```

3. Add one entry at the end of the test group in `povwintests.vcxproj`: `<ClCompile Include="..\..\tests\windows\test_<area>.cpp" />`, with the metadata shown there for `cmedit` files if it includes `cmedit` headers. A product `.cpp` it needs goes at the end of the product group.
4. A host stub is needed only when the link reports an unresolved function or variable of the host (`pvengine.cpp`, `pvtheme.cpp`, ...), which happens when a new product file is added or the editor starts calling a new host function. Add it to `hoststubs.cpp`, declared by the host's own header where that header compiles alone, with one comment line naming the real one; it must be inert (false, 0, NULL or empty; shows and writes nothing).

A group that throws, makes no checks or shares its name with another counts as a failed check.

An expected value is what the product's documented rule says, never what the product returns today. Where the product breaks its own rule and is not corrected yet, put `KNOWN_DEFECT ("what is wrong") ;` before the check: it is printed as `KNOWN`, counted apart, and does not fail the run. Once the product is corrected the marked check passes, and that fails the run until the mark is taken out.

## Limits

The tests create no windows and run no message loop. They write no registry key and read none except under a key name that does not exist (set `EditRegistryBase` to one first). They do not touch the clipboard. Files are written only in a temporary folder the test creates and removes. Tests that need Scintilla or a dialog belong to a later stage, which also needs the editor's resources (`windows/pvengine.rc`) compiled into the program.

The `Backdrop...`, `MessagePane...`, `Editor...`, `MenuBar...` and `ClickMenu...` groups are the exceptions to "no windows", and so is `ShutdownReasonOfTheWindow`, which needs a window to give a reason for. Each `Backdrop...` group creates a Scintilla window with `WS_POPUP` that is never shown, sends it messages directly (no message loop), paints it into a memory bitmap with `WM_PRINTCLIENT`, and destroys it. The `MessagePane...` groups that look at the pane do the same with the message pane itself (`cmedit\msgpane.cpp`), created in a container window that is never shown; the pane is one per process, so each group takes it down before it ends. The `Editor...`, `MenuBar...` and `ClickMenu...` groups create editors, and some of them the row of tabs, in such a container: what happens to a file, and what can be chosen in a menu, depends on the text in front. Menus are made as the program makes them, and none is ever shown. The Scintilla window class is registered once for the process if the program has not registered it, and stays registered until the process ends. Behavior that only shows on a visible window (invalidation, `WM_PAINT`, Direct2D drawing to the window's own render target) cannot be checked this way.
