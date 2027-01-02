//******************************************************************************
///
/// @file windows/pvhelp.h
///
/// The program's help: the help file, or the same pages on the web.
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

#ifndef POVRAY_WINDOWS_PVHELP_H
#define POVRAY_WINDOWS_PVHELP_H

#include <windows.h>

#include <string>

// The help is in the help file, povray.chm. A program that has none shows the same pages on the web, in the user's browser. That happens
// only when the user asks for help. The settings can name another place for the pages, which comes before both.

namespace povwin
{

// Where the help file is, if there is one.
void SetHelpFile (const std::string &Name) ;

// What the program tells the site about itself, if it asks for help there (HelpAsker in pvhelppages.h). Version is this program's, without what
// tells its builds apart; Before is the version that was used before it. Either of the last two can be empty.
void SetHelpAsker (const std::string &Version, const std::string &Build, const std::string &Before) ;

// The other place, as somebody has written it into the settings (HelpSite in pvhelppages.h). What comes back is the address that the program
// makes of it; it is empty if Setting can't be used, and the help stays where it is without one.
std::string SetHelpSite (const std::string &Setting) ;

// Shows what the help has about a word; about which words it has something says FindHelp (). F1 asks for the same word from then on.
void ShowHelp (const std::string &Word) ;

void ShowHelpContents (void) ;

// F1 in a message box or a dialog comes as WM_HELP, which doesn't say what it is about: whatever opens one that has help names the word
// for it before.
void SetHelpWord (const std::string &Word) ;
void ShowHelpOnThatWord (void) ;

// Shows a word in the help file. false: the help is not in such a file, or it did not open.
bool ShowInHelpFile (HWND Owner, const std::string &Word) ;

}

#endif // POVRAY_WINDOWS_PVHELP_H
