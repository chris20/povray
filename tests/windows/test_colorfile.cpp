//******************************************************************************
///
/// @file tests/windows/test_colorfile.cpp
///
/// Tests of the editor's colors in files, windows/cmedit/colorfile.cpp.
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

#include "cmedit/cmedit.h"
#include "cmedit/cscintilla.h"
#include "cmedit/settings.h"
#include "cmedit/colorfile.h"
#include "cmedit/eventhandlers.h"
#include "cmedit/options.h"
#include "cmedit/editorinterface.h"
#include "pvcommands.h"
#include "pvedit.h"

#include <stdio.h>
#include <string>
#include <vector>

#include "check.h"

// The editor's colors in a file of their own (cmedit/colorfile.h): what is written can be read again in full, a file from somebody else can be
// anything, and no file that holds something else is written over.

extern CodemaxColors    CJCColours ;
extern CodemaxColors    DefaultColours ;
extern CodemaxFontStyles DefaultFontStyles ;
extern EditConfigStruct EditConfig ;

using namespace povwin ;

namespace
{

// a folder of its own below the temporary one; the files that the test names are removed with it
class Folder
{
public:
  Folder ()
  {
    char base [MAX_PATH] ;
    char name [MAX_PATH + 64] ;

    GetTempPathA (sizeof (base), base) ;
    sprintf (name, "%spovwintests-colors-%lu-%lu", base, (unsigned long) GetCurrentProcessId (), (unsigned long) GetTickCount ()) ;
    m_Path = name ;
    CreateDirectoryA (name, NULL) ;
  }

  ~Folder ()
  {
    for (const std::string &file : m_Files)
    {
      SetFileAttributesA (file.c_str (), FILE_ATTRIBUTE_NORMAL) ;
      DeleteFileA (file.c_str ()) ;
    }
    RemoveDirectoryA (m_Path.c_str ()) ;
  }

  std::string File (const std::string &Name)
  {
    m_Files.push_back (m_Path + "\\" + Name) ;
    return (m_Files.back ()) ;
  }

  std::string With (const std::string &Name, const std::string &Text)
  {
    std::string file = File (Name) ;
    FILE        *f = fopen (file.c_str (), "wb") ;

    if (f != NULL)
    {
      fwrite (Text.data (), 1, Text.size (), f) ;
      fclose (f) ;
    }
    return (file) ;
  }

  // the names in the folder, one behind the other
  std::string Names (void) const
  {
    WIN32_FIND_DATAA      found ;
    std::string           names ;
    HANDLE                h = FindFirstFileA ((m_Path + "\\*").c_str (), &found) ;

    if (h == INVALID_HANDLE_VALUE)
      return ("") ;
    do
      if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0)
        names += std::string (names.empty () ? "" : " ") + found.cFileName ;
    while (FindNextFileA (h, &found)) ;
    FindClose (h) ;
    return (names) ;
  }

private:
  std::string           m_Path ;
  std::vector<std::string> m_Files ;
} ;

std::string TextOfFile (const std::string &Name)
{
  std::string text ;
  char        buffer [4096] ;
  size_t      n ;
  FILE        *f = fopen (Name.c_str (), "rb") ;

  if (f == NULL)
    return ("(not there)") ;
  while ((n = fread (buffer, 1, sizeof (buffer), f)) > 0)
    text.append (buffer, n) ;
  fclose (f) ;
  return (text) ;
}

// colors and styles that are all different, some of them those of Windows
void Fill (CodemaxColors *Colors, CodemaxFontStyles *Styles)
{
  for (int i = 0 ; i < ColourCount () ; i++)
    ((COLORREF *) Colors) [i] = i % 5 == 3 ? CLR_INVALID : RGB (i * 8, 255 - i, 3 * i + 1) ;
  for (int i = 0 ; i < FontStyleCount () ; i++)
    ((BYTE *) Styles) [i] = (BYTE) (i % 5) ;
}

template<class T>
bool Same (const T &A, const T &B)
{
  return (memcmp (&A, &B, sizeof (T)) == 0) ;
}

// what a file gives; Why stands in for the colors when it gives none
struct Got
{
  CodemaxColors         Colors ;
  CodemaxFontStyles     Styles ;
  std::string           Why ;

  explicit Got (const std::string &File)
  {
    memset (&Colors, 0x11, sizeof (Colors)) ;
    memset (&Styles, 0x02, sizeof (Styles)) ;
    Why = ReadColorFile (File, &Colors, &Styles) ;
  }

  bool Untouched (void) const
  {
    CodemaxColors       colors ;
    CodemaxFontStyles   styles ;

    memset (&colors, 0x11, sizeof (colors)) ;
    memset (&styles, 0x02, sizeof (styles)) ;
    return (Same (colors, Colors) && Same (styles, Styles)) ;
  }
} ;

COLORREF Of (const CodemaxColors &Colors, const char *Name)
{
  for (int i = 0 ; i < ColourCount () ; i++)
    if (strcmp (ColourName (i), Name) == 0)
      return (((const COLORREF *) &Colors) [i]) ;
  CHECK_CONTEXT ("no color is called %s", Name) ;
  CHECK (false) ;
  return (0) ;
}

} // namespace

TEST_GROUP (ColorFileReadBack)
{
  Folder                folder ;
  CodemaxColors         colors ;
  CodemaxFontStyles     styles ;
  std::string           file = folder.File ("mine.ini") ;

  Fill (&colors, &styles) ;
  CHECK_EQ (WriteColorFile (file, colors, styles), std::string ()) ;
  Got                   got (file) ;
  CHECK_EQ (got.Why, std::string ()) ;
  CHECK (Same (got.Colors, colors)) ;
  CHECK (Same (got.Styles, styles)) ;
  CHECK_EQ (folder.Names (), std::string ("mine.ini")) ;

  // it can be read by people, and its first line says what it is
  std::string           text = TextOfFile (file) ;
  CHECK (text.compare (0, 2, "; ") == 0 && text.find ("POV-Ray for Windows") < text.find ('\n')) ;
  CHECK (text.find (CommandPath (CM_PREFSCOLORS)) < text.find ('\n')) ;
  CHECK (text.find ("\r\n[Colours]\r\n") != std::string::npos && text.find ("\r\n[Styles]\r\n") != std::string::npos) ;
  for (size_t i = 0 ; i < text.size () ; i++)
    if (text [i] == '\n' && (i == 0 || text [i - 1] != '\r'))
      CHECK (false) ;

  // the two sets that the program has, too
  CHECK_EQ (WriteColorFile (file, CJCColours, DefaultFontStyles), std::string ()) ;
  CHECK (Same (Got (file).Colors, CJCColours) && Same (Got (file).Styles, DefaultFontStyles)) ;
  CHECK_EQ (WriteColorFile (file, DefaultColours, DefaultFontStyles), std::string ()) ;
  CHECK (Same (Got (file).Colors, DefaultColours)) ;
}

TEST_GROUP (ColorFileFromOthers)
{
  Folder                folder ;

  // among other settings, as in a whole pvedit.ini; the order, the blanks and the letters' case don't matter
  Got                   whole (folder.With ("whole.ini", "[Editor]\nTabSize=3\n[colours]\nTextForeground = #102030\n\n; a comment\n[Font]\nFace=Consolas\n"
                                                          "[Styles]\nKeyword=bold\n[Recent Files]\nFile0=x\n")) ;
  CHECK_EQ (whole.Why, std::string ()) ;
  CHECK_EQ (Of (whole.Colors, "TextForeground"), RGB (0x10, 0x20, 0x30)) ;
  for (int i = 0 ; i < FontStyleCount () ; i++)
    if (strcmp (FontStyleName (i), "Keyword") == 0)
      CHECK_EQ ((int) ((const BYTE *) &whole.Styles) [i], (int) CODEMAX_FONT_BOLD) ;

  // what is missing or cannot be read is as in a new installation, whatever colors are in use; an empty value is the color of Windows
  CodemaxColors         expected = DefaultColours ;
  CodemaxFontStyles     styles = DefaultFontStyles ;
  Got                   some (folder.With ("some.ini", "[Colours]\r\nWindowBackground=\r\nTextForeground=#zz0000\r\nCommentForeground=red\r\nStringForeground=#0A0B0C\r\n"
                                                        "NumberForeground=#1234567\r\nNoSuchThing=#000000\r\n[Styles]\r\nComment=slanted\r\n")) ;
  CHECK_EQ (some.Why, std::string ()) ;
  ((COLORREF *) &expected) [0] = CLR_INVALID ;
  for (int i = 0 ; i < ColourCount () ; i++)
    if (strcmp (ColourName (i), "StringForeground") == 0)
      ((COLORREF *) &expected) [i] = RGB (10, 11, 12) ;
  CHECK (Same (some.Colors, expected)) ;
  CHECK (Same (some.Styles, styles)) ;

  // files without colors: the reason names the file, and nothing has been changed
  std::string           large (3 * 1024 * 1024, ' ') ;
  std::string           bytes ;
  for (int i = 0 ; i < 5000 ; i++)
    bytes += (char) (i * 7919 >> 3) ;
  const std::string     none [] =
  {
    folder.File ("missing.ini"),
    folder.With ("empty.ini", ""),
    folder.With ("scene.pov", "#version 3.8;\nsphere { 0, 1 }\n"),
    folder.With ("povray.ini", "Width=320\nHeight=200\n[Colours2]\nTextForeground=#102030\n"),
    folder.With ("other.ini", "[Colours]\nNoSuchThing=#102030\n"),
    folder.With ("rubbish.ini", "[Colours]\nTextForeground=blue\nTextBackground=#12\n"),
    folder.With ("outside.ini", "TextForeground=#102030\n"),
    folder.With ("bytes.ini", bytes),
    folder.With ("large.ini", "[Colours]\nTextForeground=#102030\n" + large),
  } ;
  for (const std::string &file : none)
  {
    Got                 got (file) ;
    CHECK_CONTEXT ("%s: %s", file.c_str (), got.Why.c_str ()) ;
    CHECK (got.Why.find (file.substr (file.rfind ('\\') + 1)) != std::string::npos) ;
    CHECK (got.Untouched ()) ;
  }
}

TEST_GROUP (ColorFileSaved)
{
  Folder                folder ;
  CodemaxColors         colors ;
  CodemaxFontStyles     styles ;

  Fill (&colors, &styles) ;
  // over an older file with colors: that one is replaced as a whole
  std::string           older = folder.With ("older.ini", "; by hand\n[Colours]\nTextForeground=#102030\nNoSuchThing=1\n") ;
  CHECK_EQ (WriteColorFile (older, colors, styles), std::string ()) ;
  CHECK (Same (Got (older).Colors, colors)) ;
  CHECK (TextOfFile (older).find ("by hand") == std::string::npos && TextOfFile (older).find ("NoSuchThing") == std::string::npos) ;
  // also one that an editor has marked as a text in UTF-8
  std::string           marked = folder.With ("marked.ini", "\xEF\xBB\xBF; by hand\r\n\r\n [Styles]\r\nComment=bold\r\n[Colours]\r\nTextForeground=#102030\r\n") ;
  CHECK_EQ (WriteColorFile (marked, colors, styles), std::string ()) ;
  CHECK (Same (Got (marked).Colors, colors)) ;
  // an empty one has nothing to lose
  for (const char *nothing : { "", "\r\n \r\n" })
  {
    std::string         empty = folder.With ("empty.ini", nothing) ;
    CHECK_EQ (WriteColorFile (empty, colors, styles), std::string ()) ;
    CHECK (Same (Got (empty).Colors, colors)) ;
  }
  // a file that has the name of the one which is written first belongs to somebody
  std::string           beside = folder.With ("beside.ini.new", "mine\n") ;
  CHECK_EQ (WriteColorFile (folder.File ("beside.ini"), colors, styles), std::string ()) ;
  CHECK_EQ (TextOfFile (beside), std::string ("mine\n")) ;
  CHECK (Same (Got (folder.File ("beside.ini")).Colors, colors)) ;

  // a file that holds something else stays as it is: the settings of the editor (which have colors too), those of a render, a scene, notes
  const std::string     others [] =
  {
    "[Editor]\nTabSize=3\n[Colours]\nTextForeground=#102030\n",
    "[Colours]\nTextForeground=#102030\n[Recent Files]\nFile0=x\n",
    "Width=320\nHeight=200\n",
    "Width=320\n[Colours]\nTextForeground=#102030\n",
    "#version 3.8;\nsphere { 0, 1 }\n",
    "; Width=320\n; Height=200\n",
  } ;
  int                   n = 0 ;
  for (const std::string &text : others)
  {
    std::string         file = folder.With ("other" + std::to_string (++n) + ".ini", text) ;
    std::string         why = WriteColorFile (file, colors, styles) ;
    CHECK_CONTEXT ("%s: %s", text.c_str (), why.c_str ()) ;
    CHECK (why.find ("other" + std::to_string (n) + ".ini") != std::string::npos) ;
    CHECK_EQ (TextOfFile (file), text) ;
  }

  // a file that cannot be written stays, too, and nothing is left beside it
  std::string           locked = folder.With ("locked.ini", "[Colours]\nTextForeground=#102030\n") ;
  SetFileAttributesA (locked.c_str (), FILE_ATTRIBUTE_READONLY) ;
  std::string           before = folder.Names () ;
  CHECK (WriteColorFile (locked, colors, styles).find ("locked.ini") != std::string::npos) ;
  CHECK_EQ (TextOfFile (locked), std::string ("[Colours]\nTextForeground=#102030\n")) ;
  CHECK (WriteColorFile (folder.File ("no such folder\\a.ini"), colors, styles).find ("a.ini") != std::string::npos) ;
  CHECK_EQ (folder.Names (), before) ;
}

// The colors in use, taken from a file and put into one (options.h)
TEST_GROUP (ColorFileInUse)
{
  Folder                folder ;
  EditConfigStruct      config = EditConfig ;
  CStdString            settings = EditSettingsFolder ;
  CStdString            ini_folder = EditIniDir ;
  CodemaxColors         colors ;
  CodemaxFontStyles     styles ;
  std::string           own = folder.File ("pvedit.ini") ;                       // the settings that the changes are stored in

  EditSettingsFolder = EditIniDir = own.substr (0, own.rfind ('\\') + 1).c_str () ;
  Fill (&colors, &styles) ;
  std::string           file = folder.File ("colors.ini") ;
  CHECK_EQ (WriteColorFile (file, colors, styles), std::string ()) ;

  // the sets that come with the program can be had again at any time, so they are replaced without a question
  int                   asked = 0 ;
  bool                  answer = false ;
  auto                  replace = [&] { asked++ ; return (answer) ; } ;
  EditConfig.Colours = DefaultColours ;
  EditConfig.FontStyles = DefaultFontStyles ;
  CHECK_EQ (OptionsLoadColours (file, replace), std::string ()) ;
  CHECK (Same (EditConfig.Colours, colors) && Same (EditConfig.FontStyles, styles)) ;
  EditConfig.Colours = CJCColours ;
  EditConfig.FontStyles = DefaultFontStyles ;
  CHECK_EQ (OptionsLoadColours (file, replace), std::string ()) ;
  CHECK (Same (EditConfig.Colours, colors) && Same (EditConfig.FontStyles, styles)) ;
  CHECK_EQ (asked, 0) ;
  // and so are those of a file; but not those that the user has made
  OptionsSetColour (4, RGB (1, 2, 3)) ;
  CodemaxColors         own_colors = EditConfig.Colours ;
  CHECK_EQ (OptionsLoadColours (file, replace), std::string ()) ;
  CHECK_EQ (asked, 1) ;
  CHECK (Same (EditConfig.Colours, own_colors)) ;
  answer = true ;
  CHECK_EQ (OptionsLoadColours (file, replace), std::string ()) ;
  CHECK_EQ (asked, 2) ;
  CHECK (Same (EditConfig.Colours, colors) && Same (EditConfig.FontStyles, styles)) ;
  CHECK_EQ (OptionsLoadColours (file, replace), std::string ()) ;
  CHECK_EQ (asked, 2) ;
  // stored, for the next start
  CodemaxColors         stored ;
  CodemaxFontStyles     storedStyles ;
  CHECK_EQ (ReadColorFile (own, &stored, &storedStyles), std::string ()) ;
  CHECK (Same (stored, colors) && Same (storedStyles, styles)) ;

  // a style of its own is a change as well; saved, it is kept
  answer = false ;
  OptionsSetStyle (2, CODEMAX_FONT_UNDERLINE) ;
  CodemaxFontStyles     own_styles = EditConfig.FontStyles ;
  CHECK_EQ (OptionsLoadColours (file, replace), std::string ()) ;
  CHECK_EQ (asked, 3) ;
  CHECK (Same (EditConfig.FontStyles, own_styles)) ;
  std::string           second = folder.File ("second.ini") ;
  CHECK_EQ (OptionsSaveColours (second), std::string ()) ;
  CHECK (Same (Got (second).Styles, own_styles) && Same (Got (second).Colors, colors)) ;
  // a file without colors changes nothing, and nothing is asked
  CHECK (!OptionsLoadColours (folder.With ("scene.pov", "sphere { 0, 1 }\n"), replace).empty ()) ;
  CHECK (Same (EditConfig.Colours, colors) && Same (EditConfig.FontStyles, own_styles)) ;
  CHECK_EQ (OptionsLoadColours (file, replace), std::string ()) ;
  CHECK_EQ (asked, 3) ;
  CHECK (Same (EditConfig.FontStyles, styles)) ;

  // (the settings' own daily copy)
  WIN32_FIND_DATAA      found ;
  std::string           backups = own.substr (0, own.rfind ('\\')) + "\\backups" ;
  HANDLE                h = FindFirstFileA ((backups + "\\*").c_str (), &found) ;
  if (h != INVALID_HANDLE_VALUE)
  {
    do
      DeleteFileA ((backups + "\\" + found.cFileName).c_str ()) ;
    while (FindNextFileA (h, &found)) ;
    FindClose (h) ;
    RemoveDirectoryA (backups.c_str ()) ;
  }
  EditConfig = config ;
  EditSettingsFolder = settings ;
  EditIniDir = ini_folder ;
}
