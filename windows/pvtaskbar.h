//******************************************************************************
///
/// @file windows/pvtaskbar.h
///
/// The progress of a render on the button that the taskbar has for the program.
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

#ifndef POVRAY_WINDOWS_PVTASKBAR_H
#define POVRAY_WINDOWS_PVTASKBAR_H

#include <windows.h>

struct ITaskbarList3 ;

namespace povwin
{

enum ButtonState
{
  bsPlain,                              // no progress
  bsAtWork,                             // something is done, nobody knows how much of it: a bar that runs to and fro
  bsProgress,                           // green
  bsPaused,                             // yellow
  bsFailed                              // red
} ;

struct ButtonProgress
{
  ButtonState           State ;
  unsigned long long    Done ;          // of Total; both 0 for bsPlain and bsAtWork, which have no measure
  unsigned long long    Total ;
} ;

struct RenderProgress
{
  bool          Rendering ;
  bool          Paused ;
  bool          RealTime ;              // it goes on until it is stopped
  int           Percent ;               // of the picture in work
  int           Frame ;                 // which picture of an animation that is, from 1, and how many there are; both 0 for a single one
  int           Frames ;
  bool          Failed ;                // a render failed, and the user has not been at the program since
} ;

// What the button shows: of an animation the whole, not each picture from its beginning to its end; for a real-time render nothing.
ButtonProgress ProgressOnButton (const RenderProgress &Render) ;

// While the next picture of an animation is parsed the front end still gives the percentage of the one before, mostly 100. What it says
// counts for a picture only once it has changed since that picture began.
class PicturePercent
{
public:
  PicturePercent () : m_Frame (-1), m_Before (0) {}

  int Of (int Frame, int Percent) ;     // Percent, or 0 as long as it is that of the picture before

private:
  int           m_Frame ;
  int           m_Before ;              // -1: this picture has had its first news
} ;

class TaskbarButton
{
public:
  typedef ITaskbarList3 *(*Maker) (void) ;

  explicit TaskbarButton (Maker Make = NULL) ;      // NULL: Windows' own
  ~TaskbarButton () ;

  // Windows has made the button for this window (the registered message "TaskbarButtonCreated"): only from then on can it show anything.
  // That happens again when the window comes back from the icon beside the clock, and when the taskbar has been started anew. The button
  // shows then what was asked for last.
  void Created (HWND Window) ;
  // Windows is told only what has changed.
  void Show (const ButtonProgress &What) ;
  // the window goes
  void Gone (void) ;

private:
  TaskbarButton (const TaskbarButton&) ;
  TaskbarButton& operator= (const TaskbarButton&) ;

  void Tell (bool State) ;

  Maker           m_Make ;
  bool            m_Com ;               // COM was started for it, in this thread
  ITaskbarList3   *m_List ;
  HWND            m_Window ;
  ButtonProgress  m_Wanted ;
} ;

} // namespace povwin

#endif
