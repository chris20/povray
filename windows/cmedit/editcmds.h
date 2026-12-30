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

// The edit commands added to the Edit, Search, Text and Editor menus (CM_LINEDUPLICATE .. CM_BOOKMARKMARGIN,
// cscintilla_res.h). Each is a row of the command table (keymap.cpp), so it can have a key and be recorded in a
// macro. The functions below work on one editor, so that tests can call them.

bool EditCmdHandle (WORD Id) ;                         // HandleCommand: one of ours (or a menu item of a Scintilla row)
bool EditCmdRun (CScintilla *e, WORD Id) ;             // run one command on e; false: refused (read-only, nothing to do)
bool EditCmdEnabled (CScintilla *e, WORD Id) ;         // whether the menu item is enabled for e (NULL: no editor)
void EditCmdUpdateMenu (void) ;                        // SetMenuState: greying, the line-end and view ticks
void EditCmdMenuShortcuts (void) ;                     // SetMenuShortcuts: the keys shown beside the new items
int  EditCmdMenuRow (WORD Id) ;                        // the command-table row whose menu item Id is (MenuCmd), or -1

// A text that cannot be changed: that of a file that is built into the program. A command that would change the text, or
// save it, is gray then, and its key does nothing but say why. These say for every command of the editor whether it is
// one of them.
int  EditCmdRow (WORD Id) ;                            // the command-table row of a menu item or a posted command, or -1
bool EditRowChanges (int Row) ;                        // the command of this row
bool EditCmdChanges (WORD Id) ;                        // the menu item or the posted command, entries of the Insert menu too
void EditSayReadOnly (void) ;                          // why a command did nothing, in the status line

// the pieces, for tests
std::string EditCommentToken (CScintilla *e) ;         // "//" for POV-Ray and C-like files, ";" for INI, "" otherwise
std::string EditTitleCase (const std::string &Text, int CodePage) ;
std::string EditInvertCase (const std::string &Text, int CodePage) ;
int  EditMarkAll (CScintilla *e) ;                     // occurrences marked
int  EditMarkCount (CScintilla *e) ;
std::string EditDateTimeText (const SYSTEMTIME &t) ;   // "2026-11-24 03:15"

enum { IndicatorMark = 9 } ;                           // INDICATOR_CONTAINER + 1: Mark All (8 is the occurrences)

#endif
