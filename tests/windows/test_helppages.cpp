//******************************************************************************
///
/// @file tests/windows/test_helppages.cpp
///
/// Unit tests for the pages of the wiki that explain a word, and for the address that asks for them (windows/pvhelppages.cpp).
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

const std::string       Site = "https://www.povray.org/documentation/help/" ;
const std::string       Contents = "Documentation:Contents" ;

// the page about a word and the place on it, as the table writes the two
std::string PageOf (const std::string &Word)
{
  const HelpSubject     found = FindHelp (Word) ;

  return (found.Place.empty () ? found.Page : found.Page + "#" + found.Place) ;
}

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
    CHECK_EQ (PageOf (c.Word), std::string (c.Page)) ;
  }

  // the word itself is as the table has it, whatever somebody has typed: so it is always the same one for the site
  CHECK_EQ (FindHelp ("TORUS").Topic, std::string ("torus")) ;
  CHECK_EQ (FindHelp ("#fopen").Topic, std::string ("fopen")) ;
  CHECK_EQ (FindHelp ("Output_File_Name").Topic, std::string ("output_file_name")) ;
  CHECK_EQ (FindHelp ("field_render").Topic, std::string ("Field_Render")) ;
  CHECK_EQ (FindHelp ("Width").Topic, std::string ("Width")) ;
  CHECK_EQ (FindHelp ("width").Topic, std::string ("width")) ;
  CHECK_EQ (FindHelp ("file queue").Topic, std::string ("File Queue")) ;
  CHECK_EQ (FindHelp ("My_Thing;Render Window Menu;sounds").Topic, std::string ("Render Window Menu")) ;
}

TEST_GROUP (HelpAddressTellsWhoAsks)
{
  const HelpAsker       asker = { "3.8.0-beta.3", "20270103.1200.a1b2c3d4.msvc14.win64", "3.8.0-beta.2" } ;
  const std::string     who = "&version=3.8.0-beta.3&build=20270103.1200.a1b2c3d4.msvc14.win64&previous=3.8.0-beta.2" ;

  // all of a page
  CHECK_EQ (HelpAddress ("torus", asker), Site + "?topic=torus&page=Reference:Torus" + who) ;
  // a part of one. It stands there twice: a server never sees what follows the #, and the browser takes that part along to wherever it is sent
  CHECK_EQ (HelpAddress ("repeat", asker), Site + "?topic=repeat&page=Reference:Warp&section=Repeat_Warp" + who + "#Repeat_Warp") ;
  // the words by which the program asks for help about its own parts have spaces
  CHECK_EQ (HelpAddress ("File Queue", asker), Site + "?topic=File%20Queue&page=Documentation:Windows_Section_5.2&section=File_Queue_dialog" + who + "#File_Queue_dialog") ;
  // a name that has a sign with a meaning of its own in an address
  CHECK_EQ (HelpAddress ("aa_level", asker), Site + "?topic=aa_level&page=Reference:Sampling_Parameters_%26_Methods" + who) ;
  // what only tells the browser to look for the word is no part of the page
  CHECK_EQ (HelpAddress ("Round_Box", asker), Site + "?topic=Round_Box&page=Reference:Shapes.inc" + who + "#:~:text=Round_Box") ;
  CHECK_EQ (HelpAddress ("f_wood", asker), Site + "?topic=f_wood&page=Reference:Functions.inc&section=Pattern_functions" + who + "#Pattern_functions:~:text=f_wood") ;

  // nothing of what somebody has written goes into an address
  for (const char *word : { "", "My_Texture", "a&version=1", "#", "%41" })
  {
    CHECK_CONTEXT ("%s", word) ;
    CHECK_EQ (HelpAddress (word, asker), Site + "?page=Documentation:Contents" + who) ;
  }

  // what isn't known about the program is left out
  CHECK_EQ (HelpAddress ("torus", { "3.8.0-beta.3", "", "" }), Site + "?topic=torus&page=Reference:Torus&version=3.8.0-beta.3") ;
  CHECK_EQ (HelpAddress ("torus", { "3.8.0-beta.3", "msvc14.win64", "" }), Site + "?topic=torus&page=Reference:Torus&version=3.8.0-beta.3&build=msvc14.win64") ;
  CHECK_EQ (HelpAddress ("torus", { "3.8.0-beta.3", "", "3.7.0" }), Site + "?topic=torus&page=Reference:Torus&version=3.8.0-beta.3&previous=3.7.0") ;
  // and nothing in it can end its value or begin another one
  CHECK_EQ (HelpAddress ("torus", { "3.8&a=b", "x+y #z", "100%\xE4" }), Site + "?topic=torus&page=Reference:Torus&version=3.8%26a%3Db&build=x%2By%20%23z&previous=100%25%E4") ;
}

TEST_GROUP (HelpAddressOnAnotherSite)
{
  HelpAsker             asker = { "3.8.0-beta.3", "", "" } ;

  asker.Site = "http://localhost:8000/" ;
  CHECK_EQ (HelpAddress ("repeat", asker), std::string ("http://localhost:8000/?topic=repeat&page=Reference:Warp&section=Repeat_Warp&version=3.8.0-beta.3#Repeat_Warp")) ;
  CHECK_EQ (HelpAddress ("", asker), std::string ("http://localhost:8000/?page=Documentation:Contents&version=3.8.0-beta.3")) ;
  // one that has values of its own keeps them
  asker.Site = "http://localhost/help.php?set=3.8" ;
  CHECK_EQ (HelpAddress ("torus", asker), std::string ("http://localhost/help.php?set=3.8&topic=torus&page=Reference:Torus&version=3.8.0-beta.3")) ;
  CHECK_EQ (HelpAddress ("", asker), std::string ("http://localhost/help.php?set=3.8&page=Documentation:Contents&version=3.8.0-beta.3")) ;
  // a page on this computer gets the same as a site
  asker.Site = "file:///C:/docs/help.html" ;
  CHECK_EQ (HelpAddress ("Round_Box", asker), std::string ("file:///C:/docs/help.html?topic=Round_Box&page=Reference:Shapes.inc&version=3.8.0-beta.3#:~:text=Round_Box")) ;
}

TEST_GROUP (HelpSiteFromTheSettings)
{
  // a site
  for (const char *site : { "https://docs.example.org/pov/", "http://localhost:8000", "http://127.0.0.1:8000/help.php?set=3.8" })
    CHECK_EQ (HelpSite (site), std::string (site)) ;
  CHECK_EQ (HelpSite ("HTTPS://NAS/Help/"), std::string ("https://NAS/Help/")) ;

  // a page on this computer, by its address or by its path
  CHECK_EQ (HelpSite ("file:///C:/docs/help.html"), std::string ("file:///C:/docs/help.html")) ;
  CHECK_EQ (HelpSite ("File:///c:/docs/help.HTM?set=3.8"), std::string ("file:///c:/docs/help.HTM?set=3.8")) ;
  CHECK_EQ (HelpSite ("C:\\docs\\help.html"), std::string ("file:///C:/docs/help.html")) ;
  CHECK_EQ (HelpSite ("d:/docs/help.htm"), std::string ("file:///d:/docs/help.htm")) ;
  CHECK_EQ (HelpSite ("file:///C:\\docs\\help.html?from=C:\\x"), std::string ("file:///C:/docs/help.html?from=C:%5Cx")) ;
  // a path can have signs in it that mean something else in an address; an address has those written with their number already
  CHECK_EQ (HelpSite ("C:\\My docs\\50% #1 \xC3\xA4.html"), std::string ("file:///C:/My%20docs/50%25%20%231%20%C3%A4.html")) ;
  CHECK_EQ (HelpSite ("file:///C:/My docs/50%25 \xC3\xA4.html"), std::string ("file:///C:/My%20docs/50%25%20%C3%A4.html")) ;
  // and nothing in one can end the command that starts the browser with it
  CHECK_EQ (HelpSite ("http://localhost/a\" \"b"), std::string ("http://localhost/a%22%20%22b")) ;

  // All else can't be used. Above all, a line in the settings never starts a program.
  for (const char *other : { "", "  ", "www.povray.org/help/", "ftp://localhost/", "javascript:alert(1)", "http://", "https:///help", "http://?help",
                             "notepad.exe", "C:\\Windows\\notepad.exe", "file:///C:/Windows/notepad.exe", "file:///C:/Windows/notepad.exe?help.html",
                             "file:///C:/Windows/notepad.exe%00.html",
                             "C:\\docs", "C:\\docs\\", "file:///C:/docs/", "C:help.html", "docs\\help.html", "\\docs\\help.html", "file:///docs/help.html", "file:C:/docs/help.html",
                             "\\\\server\\docs\\help.html", "file://server/docs/help.html",
                             "http://localhost/#help", "file:///C:/docs/help.html#top" })           // (the place on the page comes behind the #)
  {
    CHECK_CONTEXT ("%s", other) ;
    CHECK_EQ (HelpSite (other), std::string ()) ;
  }
}

TEST_GROUP (HelpPageForTheBrowser)
{
  const std::string     page = "file:///C:/docs/help.html?topic=torus" ;

  // the commands of Firefox, and of Edge and Chrome
  CHECK_EQ (BrowserCommand (L"\"C:\\Program Files\\Mozilla Firefox\\firefox.exe\" -osint -url \"%1\"", page),
            L"\"C:\\Program Files\\Mozilla Firefox\\firefox.exe\" -osint -url \"file:///C:/docs/help.html?topic=torus\"") ;
  CHECK_EQ (BrowserCommand (L"\"C:\\Edge\\msedge.exe\" --single-argument %1", page), L"\"C:\\Edge\\msedge.exe\" --single-argument file:///C:/docs/help.html?topic=torus") ;
  // one that has no place for an address gets it at its end
  CHECK_EQ (BrowserCommand (L"C:\\browser.exe", page), L"C:\\browser.exe \"file:///C:/docs/help.html?topic=torus\"") ;
}

TEST_GROUP (HelpPageOfAnUnknownWord)
{
  for (const char *word : { "", ";", " ", "#", "My_Texture", "toru", "torus_", "a b", "%41", "../Main_Page", "Rendering", "Menu", "*", "3" })
  {
    CHECK_CONTEXT ("%s", word) ;
    CHECK_EQ (PageOf (word), Contents) ;
    CHECK_EQ (FindHelp (word).Topic, std::string ()) ;
  }
}

TEST_GROUP (HelpPagesOfTheProgram)
{
  // every word by which the program itself asks for help has a page
  std::vector<std::string>      words =
  {
    "Adding New Resolutions", "Bug Reports", "Contributors to POV-Ray", "File Queue", "Keep Single Instance", "Preset Rendering Options",
    "Render Window", "Render Window Menu", "Run Benchmark", "Scene Description Language", "Support Library Licenses", "Toolbar Command Line",
    "alternate render file", "associations", "auto-reload", "command-line dialog", "command-line options", "drag and drop", "welcome",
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
    CHECK (!FindHelp (word).Topic.empty () && PageOf (word) != Contents) ;
  }
  CHECK_EQ (PageOf ("Scene Description Language"), std::string ("Documentation:Reference_Table_of_Contents")) ;
  CHECK_EQ (PageOf ("welcome"), std::string ("Documentation:Windows_Table_of_Contents")) ;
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
      CHECK (_stricmp (PageOf (word).c_str (), here.c_str ()) == 0) ;
      CHECK_EQ (FindHelp (word).Topic, word) ;
      words++ ;
    }
  }
  CHECK (words > 900) ;
}
