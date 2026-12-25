//******************************************************************************
///
/// @file windows/pvask.h
///
/// A question that must be answered, with a button of its own for each answer:
/// a task dialog of Windows' own, which lays itself out for the scaling of the
/// screen it is on. Pure Win32, no pvengine globals.
///
/// @copyright
/// @parblock
///
/// Persistence of Vision Ray Tracer ('POV-Ray') version 3.8.
/// Copyright 1991-2018 Persistence of Vision Raytracer Pty. Ltd.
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

#ifndef PVASK_H_INCLUDED
#define PVASK_H_INCLUDED

#include <windows.h>

#include <string>
#include <vector>

namespace povwin
{

// one answer: what its button says, and a line below that in smaller print (may be empty)
struct AskChoice
{
  std::string   Text ;
  std::string   Note ;
} ;

// Shows the question and returns the index of the answer chosen. The box has neither a Cancel button nor a close box,
// so it cannot be put away without an answer. Returns -1 if it could not be shown (Windows before Vista has no task
// dialog; so has a program without version 6 of the common controls): the caller then asks in another way.
// Owner may be NULL (the question is then a window of its own on the desktop); Icon is a resource id of Instance, or 0
// for no icon; Default is the index of the answer that Enter chooses.
int AskChoices (HWND Owner, HINSTANCE Instance, int Icon, const char *Title, const char *Heading, const char *Text,
                const std::vector<AskChoice>& Choices, int Default) ;

}

#endif // PVASK_H_INCLUDED
