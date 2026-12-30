------------------------------------------------------------------------

Persistence of Vision Ray Tracer ('POV-Ray') version 3.8.
Copyright 1991-2017 Persistence of Vision Raytracer Pty. Ltd.

POV-Ray is free software: you can redistribute it and/or modify it under
the terms of the GNU Affero General Public License as published by the
Free Software Foundation, either version 3 of the License, or (at your
option) any later version.

POV-Ray is distributed in the hope that it will be useful, but WITHOUT
ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public
License for more details.

You should have received a copy of the GNU Affero General Public License
along with this program. If not, see <http://www.gnu.org/licenses/>

------------------------------------------------------------------------


Building the POV-Ray for Windows source
=======================================


About this document
-------------------

This document does not attempt to explain how POV-Ray works or how to
make modifications to it. Some of the internals of POV-Ray are highly
complex; if you wish to gain a better understanding of that topic,
please follow the link provided on the source code page mentioned below.
This document is intended only to assist you in getting the POV-Ray
source code built using an officially supported compiler on Win32 or
Win64. Furthermore, no attempt is made to cover advanced subjects such
as profile-guided optimization (though we will point out that the latter
is definitely worthwhile, if you have the time and patience).

Assistance
----------

Please use our support groups at <http://news.povray.org/> or <news://news.povray.org/>.
These groups provide the best means for support with relation to this subject.


Compilers
=========

You will need Visual Studio 2019 or later (the free Community Edition
will suffice), with the workload "Desktop development with C++" and a
Windows 10 or Windows 11 SDK. Our own builds use Visual Studio 2022.

The solution is in the folder `windows\vs2015`, and most of its projects
still name the toolset of Visual Studio 2015 (`v140`). That version can no
longer build POV-Ray for Windows, because the editor needs a compiler for
C++17. Visual Studio offers to retarget the projects to the toolset and
the SDK that you have; accept that. On the command line, name the toolset
(`v142` for Visual Studio 2019, `v143` for 2022):

    msbuild windows\vs2015\povray.sln /p:Configuration=Release /p:Platform=x64 /p:PlatformToolset=v143

Versions of Windows
-------------------

All projects are compiled for Windows 10 (`WINVER` and `_WIN32_WINNT` are
0x0A00). The headers then also declare functions that earlier versions of
Windows do not have. A program that calls one of these by name does not
even start there, so it has to be looked up while the program runs, as
`windows\pvdpi.cpp` does.



Build Steps
===========

1.  Make sure you have a working copy of the appropriate release binary
    installed. This ensures that the appropriate registry settings and
    support files are present. If you don't do this, your compiled code
    will probably not work on your machine.

2.  Open `windows\vs2015\povray.sln` in Visual Studio. Set
    'Windows Targets > GUI' as the start-up project if it is not already
    selected. Then, select the 'Generic POV-Ray > povbase' project
    and expand 'Backend Headers', then open the file `build.h` listed
    within it. Please set `BUILT_BY` to your real name (and contact info) to
    make unofficial versions distinguishable from each other. Remove the
    `#error` directive afterwards to proceed with the build. Note that
    if you do not do this you will get compile errors.

    Note: If you are building in a Git local workspace, we recommend you run
    `git update-index --skip-worktree source/base/build.h`. This will keep
    your changes to the file from being included in a commit, or overwritten
    in a pull or reset, while still allowing you to pull non-conflicting
    updates to the file).

    Between releases, the version of your build says which commit it was
    built from (see `source-doc/versioning.md`), and ends in `modified` if
    you have changed a file of that commit other than `build.h`. The project
    'Generic POV-Ray > build_id' asks Git in each build. To have some other
    identifier there, also for a release, set the environment variable
    `POV_RAY_BUILD_ID` before you start Visual Studio.

    By default, the GUI project is built, and the Console project is
    excluded. If you wish to generate a simple console version of
    POV-Ray, please modify the configuration as needed, edit
    `windows/povconfig/syspovconfig.h` to enable the definition of `_CONSOLE`
    as noted therein, and build.

    **Note:** The windows console project is intended to be a simple
    example of how to use the VFE library to make a console version of
    POV-Ray with _minimal code_. It is **not** intended to be a
    fully-featured console build of POV. If you wish to make a more
    comprehensive console version that runs on windows, please use the
    unix version as a guide - it uses the same principles (as it is also
    linked with VFE) but has more features.

3.  Once you have taken whatever steps are needed as set out above,
    select your desired build (e.g. `Release|x64`), hit F7, and wait.
    We recommend that you read the rest of this document while you are
    waiting.

    If all goes well, you should end up with the POV-Ray for Windows
    executable. All 32-bit binaries should end up in
    `windows\vs2015\bin32`, and the 64-bit ones should be in
    `windows\vs2015\bin64`.

**Note:** You should not attempt to build any of the following targets
(if they are present), as they are not actively maintained, and may
generate flawed binaries or fail to compile at all:

-   `Release-AVX|Win32` (This target would be useless, as to the best of
    our knowledge there are no 32-bit processors or operating systems with
    AVX support.)
-   `Release-SSE2|x64` (This target would be redundant, as SSE2 is a
    standard feature of the x64 architecture and is therefore implicitly
    enabled in all `x64` builds, including vanilla `Release|x64`.)

The only reason for their presence is that Visual Studio keeps insisting on
having all possible combinations of targets and configurations, no matter
how hard we try to get rid of them.

Please read the rest of this document while you're waiting for your
compile to finish, particularly the 'other things you may want to keep
in mind' at the end.


About the Editor
================

The editor is part of the program. There are no editor DLLs any more:
`cmedit32.dll`, `povcmax32.dll` and their 64-bit versions, which earlier
releases needed, are neither built nor loaded, and the switch
`/EDITDLLPATH` is accepted but does nothing.

The code is in three places:

-   `windows\cmedit` is the editor as the user sees it: tabs, files,
    commands, keys, macros, settings, and also the message pane.

-   `libraries\scintilla` is Scintilla, the component that shows and edits
    the text, and `libraries\lexilla` is Lexilla, which tells it what to
    color. They are by Neil Hodgson and others
    (<https://www.scintilla.org/>) and have a license of their own, which is
    in `License.txt` beside each. Only the files that POV-Ray needs are
    there. We added one function to Scintilla, which draws a picture behind
    the text (`SCI_SETBACKDROPFUNCTION`); without it the render cannot be
    shown there. Take it along when you update Scintilla.

-   `windows\pvedit.cpp` connects the editor with the rest of the program.

The unit tests of the editor, and of other parts of the program that need
no window, are in `tests\windows`. The README file there says how to run
them.


Other Things you May Want to Keep in Mind
=========================================

Other Compilers
---------------

If porting POV-Ray for Windows to another compiler, or even if you're
just writing a makefile for the Visual Studio version, be aware that
there is some special configuration in the project settings. The most
critical one to replicate is the entry point - POVWIN uses a custom
entry point, and unless you adjust the code, it is essential this is
called prior to the C run-time library startup code. It's also highly
likely that you will need to change the code that calls the RTL from
within POV-Ray as well, unless you are using the Microsoft RTL (or a
compatible one).

Custom Entry Point
------------------

Currently, the entry point is `POVWINStartup`, which is declared in
`pvmem.cpp`. We use this to set up a private heap prior to any memory
allocation occurring (including even allocations done to construct any
global or static classes). If `WIN_MEM_TRACKING` is defined (which it is
by default), `pvmem.cpp` replaces the standard `new`, `new[]`, `delete`,
and `delete[]` operators with its own ones.


Memory Tracking and Debugging
=============================

Apart from tracking the amount of memory used and freed, the above
tracking code, when `_DEBUG` is defined, will also provide a custom
wrapper around each memory block which records where the new or malloc
occurred. By default, `_DEBUG` also causes `EXTRA_VALIDATION` to be
defined. When this is present, each block allocated has, in addition to
the standard extra fields added to the start, a single field of length
`sizeof(ptrdiff_t)` added to the _end_ of the block. This is then
initialized with a simple hash made up from various aspects of the
block, including its address, length, and the source line it was
allocated from. This is able to be checked at any time using the
`Validate()` method to see if it has been altered since the block was
allocated (e.g. by an overrun).

Additionally, while it has not yet been implemented, the memory hooks
give us the opportunity to provide access to a low-fragmentation heap or
other useful memory allocation techniques (e.g. handling allocations
differently during renders, if we want) for the purpose of improving
performance.


The VFE Library
===============

The VFE library included with the source acts as a wrapper for the
communications system ('POVMS') that connects the POV-Ray front and
backend code (which are logically separate, and may even be on separate
computers). POVMS is a message-passing system that is platform-neutral,
thus allowing the backend to run on a different architecture than the
frontend.

VFE provides a worker thread and various abstractions that handle most
of the work of hooking a frontend up to the backend, even to the point
where a frontend may be transient or stateless (i.e. HTTP, hence the
term 'virtual'). The Windows and Unix versions of POV-Ray use VFE to
connect the frontend to the backend.

If you wish to integrate POV-Ray into your own software (subject of
course to the terms of the AGPL3), it is strongly recommended that you
first study the source of povconsole.cpp, which implements a minimal
example of how to setup and run a render. A more comprehensive example
of console integration is in the unix support code, and for a GUI
version, the windows support code should be read.

In either case, be sure to read through `source/vfe/vfesession.h`;
it is heavily commented and is intended to be the
primary reference to the API.

If you have issues with getting VFE to work with your own custom
frontend, please visit our support forums and ask about it: if there are
any bugs or shortcomings we would like to fix them. We will also try to
offer general assistance where possible, subject to time limitations.

If your project is commercial and you wish to have dedicated support,
some of the POV-Ray developers may be available for contract work,
depending on the circumstance. Please contact us for more information.


Thanks
======

The POV-Team would like to thank all those who have assisted in bringing
POV-Ray v3.8 and its predecessors to the public - you know who you are,
and we salute you.

