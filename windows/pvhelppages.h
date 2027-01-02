//******************************************************************************
///
/// @file windows/pvhelppages.h
///
/// Which page of the wiki explains a word: the help of a program that has no help file.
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

#ifndef POVRAY_WINDOWS_PVHELPPAGES_H
#define POVRAY_WINDOWS_PVHELPPAGES_H

#include <stddef.h>

#include <string>

namespace povwin
{

// What the help has about a word.
struct HelpSubject
{
  std::string   Topic ;                             // the word as the table has it; empty if the table doesn't have it
  std::string   Page ;                              // the wiki's page about it, written as in an address: "Reference:Warp"
  std::string   Place ;                             // where on that page, as an address has it behind its "#": "Repeat_Warp"; empty for all of it
} ;

// A word is a keyword of the scene language (with or without the # of a directive), an option of an INI file, a macro or function of an
// include file, or one of the words by which the program asks for help about its own parts. Upper and lower case are the same, unless there
// is a page for each. Of several words with a semicolon between them, as HTML Help takes them, it is the first one that has a page. If there
// is none, it is the contents page, without a topic: a word that isn't known never becomes part of an address.
HelpSubject FindHelp (const std::string &Words) ;

// What the program says about itself when it asks for help, and where it asks. What is empty is left out of the address.
struct HelpAsker
{
  std::string   Version ;                           // "3.8.0-beta.3"
  std::string   Build ;                             // which build of it: "20270103.1200.a1b2c3d4.msvc14.win64"
  std::string   Before ;                            // the version that was used before this one: "3.8.0-beta.2"
  std::string   Site ;                              // the address of another place for the help, from HelpSite (); empty: POV-Ray's own site
} ;

// The address to open for a word. It is one place on POV-Ray's own site, which knows where the help is. So the pages can be moved or written
// anew for a later version, and the site can still lead each older program to what fits it. These names are an agreement with the site: a
// program that somebody has goes on using them.
//   topic      the word, if it is known
//   page       the wiki's page about it, and section the part of it
//   version, build, previous       what HelpAsker says
std::string HelpAddress (const std::string &Words, const HelpAsker &Asker) ;

// Another place for the help, as somebody has written it into the settings (in UTF-8): the address of a site, or of a page (.html, .htm) on
// this computer, or the full path of such a page. What comes back is an address that the values above can follow. It is empty if the text
// can't be used: a line in the settings can lead the help elsewhere, but it never starts a program.
std::string HelpSite (const std::string &Setting) ;

// The command that opens an address in the browser. Template is what Windows keeps for the browser, with %1 where the address belongs.
std::wstring BrowserCommand (const std::wstring &Template, const std::string &Address) ;

// A place in the wiki, and the words that it explains, with a space between them. A * in it stands for the word.
struct HelpPlace
{
  const char    *Page ;
  const char    *Words ;
} ;

extern const HelpPlace  HelpPlaces [] ;
extern const size_t     HelpPlaceCount ;

}

#endif // POVRAY_WINDOWS_PVHELPPAGES_H
