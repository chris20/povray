//******************************************************************************
///
/// @file windows/pvsizes.h
///
/// The entries of the menu Size and Quality, worked out from the sections of the file
/// with the sizes (quickres.ini). No window, so that the tests can use it.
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

#ifndef POVRAY_WINDOWS_PVSIZES_H
#define POVRAY_WINDOWS_PVSIZES_H

#include <map>
#include <string>
#include <vector>

// The list on the toolbar has every section of the file under its own name: "[800x600, No AA]", "[800x600, AA 0.3]". The menu
// has one entry for such a pair, "800 x 600", and Smooth Edges changes between the two. A name says nothing for certain, since
// users write sections of their own: what counts is what a section sets.

namespace povwin
{

struct SizeSection
{
  std::string           Name ;                  // with its brackets, as the list on the toolbar has it
  int                   Width = 0 ;             // 0: it does not set it
  int                   Height = 0 ;
  bool                  Smooth = false ;        // antialiasing is on
  bool                  Other = false ;         // it sets something besides size and antialiasing
  std::map<std::string, double> Antialiasing ;  // the values of antialiasing, by the names of their options
} ;

// The sections of a file with this text, in its order. An option can be spelled as in an INI file or as on the command line.
std::vector<SizeSection> ReadSizes (const std::string& Ini) ;

struct SizeEntry
{
  std::string           Text ;                  // "800 x 600", or the name of a section that has an entry of its own
  int                   Plain ;                 // the section without antialiasing, and the one with it; -1: there is none
  int                   Smooth ;
} ;

// Each size once, the smallest first. Below them, each with an entry of its own, are the sections that set something else as
// well or give no size, and a third one for the same size.
std::vector<SizeEntry> SizeEntries (const std::vector<SizeSection>& Sections) ;

// Leaves at most so many entries. The one with the number Keep stays; it is the last then if its place is gone.
void LimitEntries (std::vector<SizeEntry>& Entries, int Most, int Keep) ;

// The number of the entry that a section belongs to, or -1.
int EntryOfSection (const std::vector<SizeEntry>& Entries, const std::vector<SizeSection>& Sections, int Section) ;

// The section to render with, for an entry that has been chosen: with smooth edges or without, if it has both.
int SectionOfEntry (const SizeEntry& Entry, bool Smooth) ;

}

#endif
