//******************************************************************************
///
/// @file tests/windows/test_helppages.cpp
///
/// Unit tests for the pages of the wiki that explain a word (windows/pvhelppages.cpp).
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

#include "pvhelppages.h"

#include <windows.h>

#include <string.h>

#include <string>
#include <vector>

#include "check.h"
#include "pvcommands.h"
#include "pvnotices.h"
#include "pvprefsdata.h"

using namespace povwin ;

namespace
{

const std::string       Site = "https://wiki.povray.org/content/" ;
const std::string       Contents = Site + "Documentation:Contents" ;

std::vector<std::string> SplitAt (const std::string &Text, char Mark)
{
  std::vector<std::string>      parts ;
  size_t                        at = 0 ;

  for (size_t end ; (end = Text.find (Mark, at)) != std::string::npos ; at = end + 1)
    parts.push_back (Text.substr (at, end - at)) ;
  parts.push_back (Text.substr (at)) ;
  return (parts) ;
}

} // namespace

TEST_GROUP (HelpPageOfAWord)
{
  static const struct
  {
    const char  *Word ;
    const char  *Page ;
  } cases [] =
  {
    // keywords of the scene language
    { "torus",                  "Reference:Torus" },
    { "aa_level",               "Reference:Sampling_Parameters_%26_Methods" },
    { "TORUS",                  "Reference:Torus" },
    { "fopen",                  "Reference:File_I/O_Directives#The_fopen_Directive" },
    { "#fopen",                 "Reference:File_I/O_Directives#The_fopen_Directive" },
    // of several places the one that is meant most often
    { "union",                  "Reference:Union" },
    { "repeat",                 "Reference:Warp#Repeat_Warp" },
    { "gamma",                  "Reference:Image_Map#The_Gamma_Option" },
    { "srgb",                   "Reference:Color_Expressions#sRGB_Colors" },
    // where one part of a page explains many words, the place of this one
    { "acos",                   "Reference:Numeric_Expressions#Index_Entry_acos" },
    // both ways of spelling
    { "gray",                   "Reference:Color_Expressions#Color_Operators" },
    { "grey",                   "Reference:Color_Expressions#Color_Operators" },
    // options of INI files
    { "Output_File_Name",       "Reference:File_Output_Options#Output_File_Name" },
    { "output_file_name",       "Reference:File_Output_Options#Output_File_Name" },
    { "Test_Abort_Count",       "Reference:General_Output_Options#Index_Entry_test_abort_count_ini-option" },
    { "BSP_MaxDepth",           "Reference:Tracing_Options#BSP_Bounding" },
    // a word that is an option and a keyword too: as it is spelled in each
    { "Width",                  "Reference:General_Output_Options#Index_Entry_width_ini-option" },
    { "width",                  "Reference:Rainbow" },
    // macros and functions of the include files
    { "Round_Box_Union",        "Reference:Shapes.inc#Index_Entry_round_box_union" },
    { "f_torus",                "Reference:Functions.inc#Index_Entry_include_files_f_torus" },
    { "CHSL2RGB",               "Reference:Colors.inc#Index_Entry_include_files_CHSL2RGB" },
    { "chsl2rgb",               "Reference:Colors.inc#Index_Entry_include_files_CHSL2RGB" },
    // those that have no place of their own on the page: the browser looks for the word there
    { "Round_Box",              "Reference:Shapes.inc#:~:text=Round_Box" },
    { "set_camera",             "Reference:Screen.inc#:~:text=Set_Camera" },
    { "f_wood",                 "Reference:Functions.inc#Pattern_functions:~:text=f_wood" },
    // several words, as a window has them that tells about several things at once
    { "Output_File_Name;Render Window Menu;sounds",     "Reference:File_Output_Options#Output_File_Name" },
    { "My_Thing;Render Window Menu;sounds",             "Documentation:Windows_Section_5.3#The_Render_Window_context_menu" },
    { "; torus ;",              "Reference:Torus" },
  } ;

  for (const auto &c : cases)
  {
    CHECK_CONTEXT ("%s", c.Word) ;
    CHECK_EQ (HelpPage (c.Word), Site + c.Page) ;
  }
}

TEST_GROUP (HelpPageOfAnUnknownWord)
{
  // (nothing of what somebody has written goes into an address)
  for (const char *word : { "", ";", " ", "#", "My_Texture", "toru", "torus_", "a b", "%41", "../Main_Page", "Rendering", "Menu", "*", "3" })
  {
    CHECK_CONTEXT ("%s", word) ;
    CHECK_EQ (HelpPage (word), Contents) ;
  }
}

TEST_GROUP (HelpPagesOfTheProgram)
{
  // every word by which the program itself asks for help has a page
  std::vector<std::string>      words =
  {
    "Adding New Resolutions", "Bug Reports", "Contributors to POV-Ray", "File Queue", "Keep Single Instance", "Preset Rendering Options",
    "Render Window", "Render Window Menu", "Run Benchmark", "Scene Description Language", "Support Library Licenses", "Toolbar Command Line",
    "associations", "auto-reload", "command-line dialog", "command-line options", "drag and drop", "welcome",
  } ;
  RenderEnd                     end = RenderEnd () ;

  for (int id : { CM_MENUFILE, CM_MENUEDIT, CM_MENUSEARCH, CM_MENUVIEW, CM_MENUINSERT, CM_MENURENDER, CM_MENUOPTIONS, CM_MENUTOOLS, CM_MENUWINDOW, CM_MENUHELP,
                  CM_CLICKTEXT, CM_CLICKPANE, CM_CLICKTAB, CM_CLICKRENDER, CM_CLICKPICTURE, CM_CLICKTRAY })
    words.push_back (MenuHelpKeyword (id)) ;
  for (int page = 0 ; page < ppCount ; page++)
    words.push_back (PrefPageHelp (page)) ;
  end.Finished = end.BehindText = end.Moved = end.Hdr = end.Sound = true ;
  for (const Notice &notice : NoticesAfter (end))
    words.push_back (notice.Help) ;
  end.File = "a.png" ;
  for (const Notice &notice : NoticesAfter (end))
    words.push_back (notice.Help) ;

  for (const std::string &word : words)
  {
    CHECK_CONTEXT ("%s", word.c_str ()) ;
    CHECK (!word.empty ()) ;
    CHECK (HelpPage (word).size () > Site.size () && HelpPage (word) != Contents) ;
  }
  CHECK_EQ (HelpPage ("Scene Description Language"), Site + "Documentation:Reference_Table_of_Contents") ;
  CHECK_EQ (HelpPage ("welcome"), Site + "Documentation:Windows_Table_of_Contents") ;
}

TEST_GROUP (HelpPlacesAreWellFormed)
{
  size_t        words = 0 ;

  CHECK (HelpPlaceCount > 200) ;
  for (size_t i = 0 ; i < HelpPlaceCount ; i++)
  {
    const std::string   page = HelpPlaces [i].Page ;

    CHECK_CONTEXT ("%s", page.c_str ()) ;
    CHECK (page.compare (0, 10, "Reference:") == 0 || page.compare (0, 14, "Documentation:") == 0) ;
    CHECK_EQ (page.find_first_not_of ("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_:/.-#%*~="), std::string::npos) ;
    CHECK (page.find_first_of ("~=") == std::string::npos || (page.find ('#') < page.find (":~:text=*") && page.find (":~:text=*") + 9 == page.size ())) ;
    CHECK (page.find ('#') == page.rfind ('#') && page.find ('*') == page.rfind ('*')) ;
    CHECK (i == 0 || strcmp (HelpPlaces [i - 1].Page, HelpPlaces [i].Page) < 0) ;                       // (in order, and each place once)

    // each word leads to this place: none stands at two of them
    for (const std::string &word : SplitAt (HelpPlaces [i].Words, ' '))
    {
      std::string       here = page ;
      const size_t      star = here.find ('*') ;

      if (star != std::string::npos)
        here.replace (star, 1, word) ;
      CHECK_CONTEXT ("%s, word %s", page.c_str (), word.c_str ()) ;
      CHECK (!word.empty ()) ;
      CHECK (_stricmp (HelpPage (word).c_str (), (Site + here).c_str ()) == 0) ;
      words++ ;
    }
  }
  CHECK (words > 900) ;
}
