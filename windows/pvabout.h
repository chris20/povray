//******************************************************************************
///
/// @file windows/pvabout.h
///
/// The About box of POV-Ray for Windows: a task dialog of Windows' own, which
/// lays itself out for the scaling of the screen it is on. Pure Win32, no
/// pvengine globals: the caller gives the texts and carries out what is chosen.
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

#ifndef PVABOUT_H_INCLUDED
#define PVABOUT_H_INCLUDED

#include <windows.h>

namespace povwin
{

// What can be chosen in the box. What each choice does is the caller's business (AboutBoxInfo::Chosen).
typedef enum
{
  abLicense,                    // the links
  abCredits,
  abLibraries,
  abWebSite,
  abReportProblem,
  abCopyDetails                 // a button; the box stays open
} AboutBoxChoice ;

struct AboutBoxInfo
{
  HWND            Owner ;       // the box is modal to this window and centered on it
  HINSTANCE       Instance ;
  int             Icon ;        // the resource id of the icon shown beside the name
  int             IconSize ;    // in pixels, for the owner's screen
  const char      *Name ;       // the heading; the caption is "About " and the name
  const char      *Version ;
  const char      *Build ;      // who built the program, and what that means for support
  const char      *Copyright ;
  const char      *Legal ;      // no warranty, and the license; the box adds that its License link shows the license
  const char      *LicenseElsewhere ;   // the sentence that says where the license can be read when the box has no links
  bool            HelpLinks ;   // the links that open a topic of the help file are shown
  bool            UpdateCheck ; // "Check for updates" is offered

  // Called while the box is open, with the box as the window that owns whatever the choice opens. For abCopyDetails
  // the result says whether the details were copied; for the links it is not used.
  bool            (*Chosen) (HWND Box, AboutBoxChoice Choice) ;
} ;

// Shows the box and returns when it is closed: true if "Check for updates" closed it (the caller then runs the check
// with the box out of the way, as the menu command does), false otherwise.
bool ShowAboutDialog (const AboutBoxInfo& Info) ;

}

#endif // PVABOUT_H_INCLUDED
