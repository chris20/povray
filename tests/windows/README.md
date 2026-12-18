# Tests of the Windows GUI's logic

`povwintests` is a console program that checks the parts of POV-Ray for Windows' GUI that need no window: DPI arithmetic, the tab model, and similar. It compiles the product source files it tests itself (`windows\vs2015\povwintests.vcxproj`, with the settings `povray.vcxproj` gives them) and links nothing of the GUI. It is in `povray.sln`; nothing depends on it.

## Build and run

- Visual Studio: build the `povwintests` project, or the whole solution.
- Command line: `msbuild windows\vs2015\povwintests.vcxproj /p:Configuration=Release /p:Platform=x64 /p:SolutionDir=<repository>\windows\vs2015\` (add `/p:PlatformToolset=v143` for Visual Studio 2022).
- Run `windows\vs2015\bin64\povwintests64.exe` (Win32: `bin32\povwintests32.exe`; Debug builds end in `d`). With no arguments it runs every group; group names as arguments run only those; `--list` lists the groups.
- Output: a `FAIL file(line): ...` block for each failed check (with both values and the context), one line per group, and last `RESULT n of m checks failed`. The exit code is 1 if any check failed, else 0.

## Adding a test file

1. Create `tests\windows\test_<area>.cpp` with the licence header the other files carry. Include the product header, then `"check.h"`.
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

3. Add one line at the end of the test group in `povwintests.vcxproj`: `<ClCompile Include="..\..\tests\windows\test_<area>.cpp" />`. A product `.cpp` it needs goes at the end of the product group, with the metadata shown there for a `cmedit` file.

A group that throws, makes no checks or shares its name with another counts as a failed check.

## Limits

The tests create no windows and run no message loop. They write no registry key and read none except under a key name that does not exist. They do not touch the clipboard. Files are written only in a temporary folder the test creates and removes. Tests that need Scintilla or a dialog belong to a later stage.
