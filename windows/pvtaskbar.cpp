//******************************************************************************
///
/// @file windows/pvtaskbar.cpp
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

#include <windows.h>
#include <objbase.h>
#include <shobjidl.h>

#include <algorithm>

#include "pvtaskbar.h"

namespace povwin
{

namespace
{

const TBPFLAG           Flags [] = { TBPF_NOPROGRESS, TBPF_INDETERMINATE, TBPF_NORMAL, TBPF_PAUSED, TBPF_ERROR } ;     // ButtonState

ITaskbarList3 *WindowsOwn (void)
{
  ITaskbarList3         *list = NULL ;

  if (FAILED (CoCreateInstance (__uuidof (TaskbarList), NULL, CLSCTX_INPROC_SERVER, IID_PPV_ARGS (&list))))
    return (NULL) ;
  if (FAILED (list->HrInit ()))
  {
    list->Release () ;
    return (NULL) ;
  }
  return (list) ;
}

} // namespace

ButtonProgress ProgressOnButton (const RenderProgress &Render)
{
  const ButtonProgress  plain = { bsPlain, 0, 0 } ;
  const ButtonProgress  at_work = { bsAtWork, 0, 0 } ;
  const ButtonProgress  failed = { bsFailed, 1, 1 } ;
  const int             frames = std::max (Render.Frames, 1) ;
  const int             before = std::min (std::max (Render.Frame - 1, 0), frames - 1) ;
  ButtonProgress        p = { bsProgress, before * 100ull + std::min (std::max (Render.Percent, 0), 100), frames * 100ull } ;

  if (!Render.Rendering)
    return (Render.Failed ? failed : plain) ;
  if (Render.RealTime)
    return (plain) ;
  if (Render.Paused)
  {
    p.State = bsPaused ;
    p.Done = std::max (p.Done, p.Total / 10) ;      // enough of the color to be seen
    return (p) ;
  }
  return (p.Done == 0 ? at_work : p) ;
}

int PicturePercent::Of (int Frame, int Percent)
{
  if (Frame != m_Frame)
  {
    m_Frame = Frame ;
    m_Before = Percent ;
  }
  else if (Percent != m_Before)
    m_Before = -1 ;
  return (m_Before == -1 ? Percent : 0) ;
}

TaskbarButton::TaskbarButton (Maker Make) : m_Make (Make != NULL ? Make : &WindowsOwn), m_Com (false), m_List (NULL), m_Window (NULL)
{
  m_Wanted.State = bsPlain ;
  m_Wanted.Done = m_Wanted.Total = 0 ;
}

TaskbarButton::~TaskbarButton ()
{
  Gone () ;
}

void TaskbarButton::Created (HWND Window)
{
  if (!m_Com)
    m_Com = SUCCEEDED (CoInitializeEx (NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE)) ;
  if (m_List != NULL)
    m_List->Release () ;
  m_List = m_Make () ;                              // anew: the old one may know a taskbar that is no more
  m_Window = Window ;
  if (m_Wanted.State != bsPlain)
    Tell (true) ;
}

void TaskbarButton::Show (const ButtonProgress &What)
{
  const bool            state = What.State != m_Wanted.State ;

  if (!state && What.Done == m_Wanted.Done && What.Total == m_Wanted.Total)
    return ;
  m_Wanted = What ;
  Tell (state) ;
}

void TaskbarButton::Gone (void)
{
  if (m_List != NULL)
    m_List->Release () ;
  m_List = NULL ;
  if (m_Com)
    CoUninitialize () ;
  m_Com = false ;
}

void TaskbarButton::Tell (bool State)
{
  if (m_List == NULL)
    return ;
  if (State)
    m_List->SetProgressState (m_Window, Flags [m_Wanted.State]) ;
  if (m_Wanted.Total != 0)                          // (a value would make the bar that runs to and fro a green one)
    m_List->SetProgressValue (m_Window, m_Wanted.Done, m_Wanted.Total) ;
}

} // namespace povwin
