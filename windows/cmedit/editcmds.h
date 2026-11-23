//******************************************************************************
///
/// @file windows/cmedit/editcmds.h
///
/// This file is part of the CodeMax editor support code.
///
/// @author Christopher J. Cason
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

#ifndef __EDITCMDS_H__
#define __EDITCMDS_H__

#include <string>
#include <vector>

class CScintilla ;

// Round 4 (coder E): the edit commands of the Edit, Search, Text and Editor menus added in round 4 (CM_LINEDUPLICATE ..
// CM_BOOKMARKMARGIN, cscintilla_res.h). Each is a row of the command table (keymap.cpp), so it can have a key and be
// recorded in a macro. The functions below work on one editor and are what the harness tests.

bool EditCmdHandle (WORD Id) ;                         // HandleCommand: one of ours (or a menu item of a Scintilla row)
bool EditCmdRun (CScintilla *e, WORD Id) ;             // run one command on e; false: refused (read-only, nothing to do)
bool EditCmdEnabled (CScintilla *e, WORD Id) ;         // whether the menu item is enabled for e (NULL: no editor)
void EditCmdUpdateMenu (void) ;                        // SetMenuState: greying, the line-end and view ticks
void EditCmdMenuShortcuts (void) ;                     // SetMenuShortcuts: the keys shown beside the new items
int  EditCmdMenuRow (WORD Id) ;                        // the command-table row whose menu item Id is (MenuCmd), or -1

// the pieces, for the harness
std::string EditCommentToken (CScintilla *e) ;         // "//" for POV-Ray and C-like files, ";" for INI, "" otherwise
std::string EditTitleCase (const std::string &Text, int CodePage) ;
std::string EditInvertCase (const std::string &Text, int CodePage) ;
int  EditMarkAll (CScintilla *e) ;                     // occurrences marked
int  EditMarkCount (CScintilla *e) ;
std::string EditDateTimeText (const SYSTEMTIME &t) ;   // "2026-11-24 03:15"

enum { IndicatorMark = 9 } ;                           // INDICATOR_CONTAINER + 1: Mark All (8 is the occurrences)

#endif
