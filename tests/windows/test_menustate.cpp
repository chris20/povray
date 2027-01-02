//******************************************************************************
///
/// @file tests/windows/test_menustate.cpp
///
/// Tests of windows/pvmenustate.cpp: which entries of the menu bar can be chosen and
/// which have a tick, before, during and after a render.
///
/// @copyright
/// @parblock
///
/// Persistence of Vision Ray Tracer ('POV-Ray') version 3.8.
/// Copyright 1991-2017 Persistence of Vision Raytracer Pty. Ltd.
///
/// POV-Ray is free software: you can redistribute it and/or modify
/// it under the terms of the GNU Affero General Public License as
/// published by the Free Software Foundation, either version 3 of the
/// License, or (at your option) any later version.
///
/// POV-Ray is distributed in the hope that it will be useful,
/// but WITHOUT ANY WARRANTY; without even the implied warranty of
/// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
/// GNU Affero General Public License for more details.
///
/// You should have received a copy of the GNU Affero General Public License
/// along with this program.  If not, see <http://www.gnu.org/licenses/>.
///
/// ----------------------------------------------------------------------------
///
/// POV-Ray is based on the popular DKB raytracer version 2.12.
/// DKBTrace was originally written by David K. Buck.
/// DKBTrace Ver 2.0-2.12 were written by David K. Buck & Aaron A. Collins.
///
/// @endparblock
///
//******************************************************************************

#include <windows.h>

#include "pvmenustate.h"
#include "pvcommands.h"
#include "resource.h"

#include <algorithm>
#include <set>
#include <string>
#include <vector>

#include "check.h"

using namespace povwin ;

namespace
{

// the entries that can be chosen, in the order of the function's list, and behind them those with a tick: "Start
// Rendering, Demo | Toolbar"
std::string Shown (const MenuFacts& Facts)
{
  std::string enabled ;
  std::string checked ;

  for (const MenuEntryState& s : MenuStates (Facts))
  {
    if (s.Enabled)
      enabled += (enabled.empty () ? "" : ", ") + CommandName (s.Id) ;
    if (s.Checked)
      checked += (checked.empty () ? "" : ", ") + CommandName (s.Id) ;
  }
  return (enabled + " | " + checked) ;
}

bool Enabled (const MenuFacts& Facts, int Id)
{
  for (const MenuEntryState& s : MenuStates (Facts))
    if (s.Id == Id)
      return (s.Enabled) ;
  return (false) ;
}

bool Checked (const MenuFacts& Facts, int Id)
{
  for (const MenuEntryState& s : MenuStates (Facts))
    if (s.Id == Id)
      return (s.Checked) ;
  return (false) ;
}

// a scene in front, nothing rendered so far
MenuFacts AtStart ()
{
  MenuFacts f ;

  f.ToRender = f.SceneInFront = f.Messages = f.Toolbar = f.ToolbarShown = f.TrayIcon = f.UpdateCheck = true ;
  return (f) ;
}

}

// every number is an entry of the bar and is there once
TEST_GROUP (MenuStateNumbers)
{
  const std::vector<int> bar = CommandsInBar () ;
  std::set<int>          seen ;

  for (const MenuEntryState& s : MenuStates (MenuFacts ()))
  {
    CHECK_CONTEXT ("%s", CommandName (s.Id).c_str ()) ;
    CHECK (std::find (bar.begin (), bar.end (), s.Id) != bar.end ()) ;
    CHECK (seen.insert (s.Id).second) ;
  }
}

TEST_GROUP (MenuStateRender)
{
  MenuFacts f = AtStart () ;

  CHECK_EQ (Shown (f), std::string ("Open Picture, Clear Messages, Copy All Messages, Toolbar, Start Rendering, Continue an Unfinished "
                                    "Render, More, Picture Settings, Animation, Render Another File, Number of Threads, Benchmark (All "
                                    "Processors), Benchmark (One Processor), Rebuild the Insert Menu's Pictures, Minimize to System "
                                    "Tray, Check for Updates, Show a Demo | Toolbar")) ;

  // from the start of a render to its end: nothing that starts one, or that changes its settings
  f.Rendering = true ;
  CHECK_EQ (Shown (f), std::string ("Clear Messages, Copy All Messages, Toolbar, Stop Rendering, Minimize to System Tray, Check for "
                                    "Updates | Toolbar")) ;
  f.Pausable = true ;
  f.RenderWindow = f.RenderWindowShown = f.PeekPossible = true ;
  CHECK_EQ (Shown (f), std::string ("Clear Messages, Copy All Messages, Toolbar, Picture in Place of the Text, Pause Rendering, Stop "
                                    "Rendering, Render Window, Minimize to System Tray, Check for Updates | Toolbar, Render Window")) ;
  f.Paused = true ;
  CHECK (Enabled (f, CM_RENDERSLEEP) && Checked (f, CM_RENDERSLEEP)) ;
  CHECK (Enabled (f, CM_STOPRENDER)) ;
  CHECK (!Enabled (f, CM_STARTRENDER)) ;

  // once it has been told to end there is nothing to tell it
  f.Paused = f.Pausable = false ;
  f.Stopping = true ;
  CHECK (!Enabled (f, CM_STOPRENDER) && !Enabled (f, CM_RENDERSLEEP) && !Enabled (f, CM_STARTRENDER)) ;

  // what is left of the facts of a render after its end has no meaning
  f.Rendering = false ;
  f.Pausable = f.Paused = f.FinishedPicture = true ;
  CHECK (!Enabled (f, CM_STOPRENDER) && !Enabled (f, CM_RENDERSLEEP) && !Checked (f, CM_RENDERSLEEP)) ;
  CHECK (Enabled (f, CM_STARTRENDER) && Enabled (f, CM_SELECTAREA) && Enabled (f, CM_RENDERWINDOW)) ;
  f.RenderWindowShown = false ;
  CHECK (Enabled (f, CM_RENDERWINDOW) && !Checked (f, CM_RENDERWINDOW)) ;
}

TEST_GROUP (MenuStateNothingToDo)
{
  MenuFacts none ;
  MenuFacts f = AtStart () ;

  // a program with nothing: what needs a picture, a text, a tray or an update check is gray
  CHECK_EQ (Shown (none), std::string ("Open Picture, More, Picture Settings, Animation, Render Another File, Number of Threads, "
                                       "Benchmark (All Processors), Benchmark (One Processor), Rebuild the Insert Menu's Pictures, "
                                       "Show a Demo | ")) ;

  // the engine has failed: nothing renders, and what does not need it can be chosen
  f.Failed = true ;
  CHECK_EQ (Shown (f), std::string ("Open Picture, Clear Messages, Copy All Messages, Toolbar, More, Picture Settings, Animation, Number "
                                    "of Threads, Minimize to System Tray, Check for Updates | Toolbar")) ;
  f.Rendering = f.Pausable = f.Paused = true ;
  CHECK (!Enabled (f, CM_STOPRENDER) && !Enabled (f, CM_RENDERSLEEP) && !Checked (f, CM_RENDERSLEEP)) ;

  // an untitled text that has been changed is saved first and can then be rendered, but there is no picture of it to go on with
  f = AtStart () ;
  f.SceneInFront = false ;
  CHECK (Enabled (f, CM_STARTRENDER) && !Enabled (f, CM_CONTINUERENDER)) ;

  // a tick needs its entry
  f.Toolbar = false ;
  CHECK (!Enabled (f, CM_USETOOLBAR) && !Checked (f, CM_USETOOLBAR)) ;

  f.SmoothPair = true ;
  CHECK (Enabled (f, CM_SMOOTHEDGES) && !Checked (f, CM_SMOOTHEDGES)) ;
  f.Smooth = true ;
  CHECK (Enabled (f, CM_SMOOTHEDGES) && Checked (f, CM_SMOOTHEDGES)) ;
  f.SmoothPair = false ;
  CHECK (!Enabled (f, CM_SMOOTHEDGES) && Checked (f, CM_SMOOTHEDGES)) ;
}

// the key of Start Rendering while the entry is gray: the status line says why nothing happens
TEST_GROUP (MenuStateWhyNoRender)
{
  const std::string failed = "The render engine has shut down after an error. Please start POV-Ray again." ;
  MenuFacts         f = AtStart () ;

  CHECK_EQ (WhyNoRender (f), std::string ()) ;
  f.SceneInFront = false ;                                                      // an untitled text that has been changed
  CHECK_EQ (WhyNoRender (f), std::string ()) ;
  f.ToRender = false ;
  CHECK_EQ (WhyNoRender (f), std::string ("There is nothing to render on this tab.")) ;
  // that it renders can be seen
  f.Rendering = true ;
  CHECK_EQ (WhyNoRender (f), std::string ()) ;
  f.Rendering = false ;
  f.Failed = true ;
  CHECK_EQ (WhyNoRender (f), failed) ;
  f = AtStart () ;
  f.Failed = true ;
  CHECK_EQ (WhyNoRender (f), failed) ;
  // it says something exactly where the entry is gray and no render runs
  for (int i = 0 ; i < 8 ; i++)
  {
    f = AtStart () ;
    f.Failed = (i & 1) != 0 ;
    f.ToRender = (i & 2) != 0 ;
    f.Rendering = (i & 4) != 0 ;
    CHECK_EQ (WhyNoRender (f).empty (), Enabled (f, CM_STARTRENDER) || f.Rendering) ;
  }
}

// the settings keep the name as the render had it, which is without a folder when the picture went into the current one
TEST_GROUP (MenuStateLastPicture)
{
  CHECK_EQ (LastPicture ("C:\\pictures\\a.png", "C:\\scenes"), std::string ("C:\\pictures\\a.png")) ;
  CHECK_EQ (LastPicture ("C:/pictures/a.png", "C:\\scenes"), std::string ("C:/pictures/a.png")) ;
  CHECK_EQ (LastPicture ("\\\\server\\share\\a.png", "C:\\scenes"), std::string ("\\\\server\\share\\a.png")) ;
  CHECK_EQ (LastPicture ("a.png", "C:\\scenes"), std::string ("C:\\scenes\\a.png")) ;
  CHECK_EQ (LastPicture ("a.png", "C:\\"), std::string ("C:\\a.png")) ;
  CHECK_EQ (LastPicture ("out\\a.png", "C:\\scenes"), std::string ("C:\\scenes\\out\\a.png")) ;
  // no picture, or one that nobody can find
  CHECK_EQ (LastPicture ("", "C:\\scenes"), std::string ("")) ;
  CHECK_EQ (LastPicture ("a.png", ""), std::string ("")) ;
}

// the scenes are where the documents are, if they were installed
TEST_GROUP (MenuStateSampleScenes)
{
  char        base [MAX_PATH] = "" ;
  char        documents [MAX_PATH] = "" ;

  CHECK (GetTempPathA (sizeof (base), base) != 0) ;
  CHECK (GetTempFileNameA (base, "pov", 0, documents) != 0) ;
  CHECK (DeleteFileA (documents) && CreateDirectoryA (documents, NULL)) ;
  const std::string folder = std::string (documents) + "\\" ;
  const std::string scenes = folder + "scenes" ;

  CHECK_EQ (SampleScenes (folder), std::string ("")) ;
  // a file with that name is no folder
  CloseHandle (CreateFileA (scenes.c_str (), GENERIC_WRITE, 0, NULL, CREATE_NEW, 0, NULL)) ;
  CHECK_EQ (SampleScenes (folder), std::string ("")) ;
  CHECK (DeleteFileA (scenes.c_str ()) != 0) ;
  CHECK (CreateDirectoryA (scenes.c_str (), NULL) != 0) ;
  CHECK_EQ (SampleScenes (folder), scenes) ;
  CHECK_EQ (SampleScenes (""), std::string ("")) ;
  CHECK (RemoveDirectoryA (scenes.c_str ()) && RemoveDirectoryA (documents)) ;
}
