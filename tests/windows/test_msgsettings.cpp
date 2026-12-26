//******************************************************************************
///
/// @file tests/windows/test_msgsettings.cpp
///
/// Tests of the colours of the parts of a line in the message pane: what they
/// are when the user chose none, their keys in [Messages], and the style made
/// from the settings (windows/cmedit/msgsettings.cpp).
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

// What these groups rely on: msgsettings.h says what the colours of the parts are to be, which keys hold them and how
// a style is made from the settings. The one file is made in a folder of its own under the system's temporary folder
// and removed again; it is not named as a settings file is, so no dated copy of it is made (SettingsFileBackup,
// cmedit/settings.cpp). No registry key is read or written, and no window is made.

#include <windows.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

#include "cmedit/msgsettings.h"

#include "check.h"

namespace
{

const double            MinContrast = 4.5 ;

struct Scheme
{
  const char  *Name ;
  COLORREF    Back ;
  COLORREF    Text ;
  COLORREF    Directive ;
} ;

// Editor colour schemes. The first three are ordinary ones, light and dark, whose text stands well clear of the
// background; the others leave little room between the two.
const Scheme            Schemes [] =
{
  { "black on white", RGB (255, 255, 255), RGB (0, 0, 0), RGB (128, 0, 128) },
  { "white on black", RGB (0, 0, 0), RGB (255, 255, 255), RGB (200, 120, 220) },
  { "light gray on dark gray", RGB (30, 30, 30), RGB (212, 212, 212), RGB (197, 134, 192) },
  { "gray on cream", RGB (253, 246, 227), RGB (101, 123, 131), RGB (203, 75, 22) },
  { "gray on dark blue", RGB (0, 43, 54), RGB (131, 148, 150), RGB (203, 75, 22) },
  { "black on mid gray", RGB (128, 128, 128), RGB (0, 0, 0), RGB (64, 0, 64) },
} ;
const int               SchemeCount = sizeof (Schemes) / sizeof (Schemes [0]) ;

// a colour as text, formatted here and not by the product
std::string Hex (COLORREF c)
{
  char        str [16] ;

  sprintf (str, "#%02X%02X%02X", (unsigned) GetRValue (c), (unsigned) GetGValue (c), (unsigned) GetBValue (c)) ;
  return (str) ;
}

// the largest difference between two colours in one channel
int Apart (COLORREF a, COLORREF b)
{
  int r = abs ((int) GetRValue (a) - (int) GetRValue (b)) ;
  int g = abs ((int) GetGValue (a) - (int) GetGValue (b)) ;
  int bl = abs ((int) GetBValue (a) - (int) GetBValue (b)) ;

  return (r > g ? (r > bl ? r : bl) : (g > bl ? g : bl)) ;
}

MessageSettings Defaults (void)
{
  MessageSettings s ;

  MessageSettingsDefaults (&s) ;
  return (s) ;
}

// the style the pane gets in a scheme from the settings
MessagePaneStyle StyleOf (const Scheme &scheme, const MessageSettings &settings)
{
  static std::string    font ;
  MessagePaneStyle      style ;
  COLORREF              kinds [mpkCount] ;

  memset (&style, 0, sizeof (style)) ;
  MessageSchemeColours (scheme.Back, scheme.Text, scheme.Directive, kinds) ;
  MessageSettingsToStyle (&settings, "Consolas", 1000, 400, scheme.Back, kinds, &style, &font) ;
  return (style) ;
}

// one letter for every part that has a colour of its own in the settings, - for every other
std::string OwnParts (const MessageSettings &s)
{
  static const char letters [] = "PVOFQLTGCB" ;
  std::string       mask ;

  for (int p = 0 ; p < mppCount ; p++)
    mask += s.PartSet [p] ? letters [p] : '-' ;
  return (mask) ;
}

bool WriteFileBytes (const std::string &path, const std::string &text)
{
  FILE *f = fopen (path.c_str (), "wb") ;

  if (f == NULL)
    return (false) ;
  bool ok = fwrite (text.data (), 1, text.size (), f) == text.size () ;
  ok = fclose (f) == 0 && ok ;
  // the profile functions are to read the file anew
  WritePrivateProfileStringA (NULL, NULL, NULL, path.c_str ()) ;
  return (ok) ;
}

// a value of [Messages] as the file has it
std::string Raw (const std::string &file, const std::string &key)
{
  char        str [256] ;

  GetPrivateProfileStringA ("Messages", key.c_str (), "(absent)", str, sizeof (str), file.c_str ()) ;
  return (str) ;
}

// A folder of its own under the system's temporary folder; its files are deleted one by one and the folder is removed
// when it goes out of scope.
class TempFolder
{
public:
  explicit TempFolder (const char *tag) : m_Ok (false)
  {
    static int counter ;
    char       base [MAX_PATH] ;
    char       name [MAX_PATH + 128] ;

    DWORD n = GetTempPathA (sizeof (base), base) ;
    if (n == 0 || n >= sizeof (base))
      return ;
    sprintf (name, "%spovwintests-%s-%lu-%lu-%d", base, tag, (unsigned long) GetCurrentProcessId (),
             (unsigned long) GetTickCount (), ++counter) ;
    m_Ok = CreateDirectoryA (name, NULL) != 0 ;
    m_Path = std::string (name) + "\\" ;
  }

  ~TempFolder ()
  {
    WIN32_FIND_DATAA         fd ;
    std::vector<std::string> names ;

    if (!m_Ok)
      return ;
    HANDLE h = FindFirstFileA ((m_Path + "*").c_str (), &fd) ;
    if (h != INVALID_HANDLE_VALUE)
    {
      do
        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0)
          names.push_back (fd.cFileName) ;
      while (FindNextFileA (h, &fd)) ;
      FindClose (h) ;
    }
    for (size_t i = 0 ; i < names.size () ; i++)
      DeleteFileA ((m_Path + names [i]).c_str ()) ;
    RemoveDirectoryA (m_Path.substr (0, m_Path.size () - 1).c_str ()) ;
  }

  bool Ok (void) const { return (m_Ok) ; }
  std::string File (const char *name) const { return (m_Path + name) ; }

private:
  std::string m_Path ;
  bool        m_Ok ;
} ;

}

//------------------------------------------------------------------------------------------------------------------------

// The colours of the parts when the user chose none: each reads against the background of any scheme. The leader is
// excepted: it is there to lead the eye, is seen, and is fainter than quiet text.
TEST_GROUP (MessagePartDefaultsRead)
{
  for (int i = 0 ; i < SchemeCount ; i++)
  {
    const Scheme      &scheme = Schemes [i] ;
    MessagePaneStyle  style = StyleOf (scheme, Defaults ()) ;

    for (int p = mppPlain + 1 ; p < mppCount ; p++)
    {
      if (p == mppLeader)
        continue ;
      CHECK_CONTEXT ("%s: part %d (%s) is %s, a contrast of %.2f", scheme.Name, p, MessagePartName (p), Hex (style.Parts [p]).c_str (),
                     MessageContrast (style.Parts [p], scheme.Back)) ;
      CHECK (MessageContrast (style.Parts [p], scheme.Back) >= MinContrast) ;
    }
    double leader = MessageContrast (style.Parts [mppLeader], scheme.Back) ;
    double quiet = MessageContrast (style.Parts [mppQuiet], scheme.Back) ;
    CHECK_CONTEXT ("%s: the leader is %s, a contrast of %.2f; quiet text is %s, a contrast of %.2f", scheme.Name,
                   Hex (style.Parts [mppLeader]).c_str (), leader, Hex (style.Parts [mppQuiet]).c_str (), quiet) ;
    CHECK (leader >= 1.3) ;
    CHECK (leader < quiet) ;
  }
}

// In an ordinary scheme the parts are told apart: normal text, a value, a switch that is on, a title and quiet text
// each differ from every other by 40 or more in one channel, and a value is blue, what is on green and a title
// purple. What shares a colour by design does so in every scheme.
TEST_GROUP (MessagePartDefaultsApart)
{
  static const char * const names [] = { "normal text", "a value", "on", "a title", "quiet text" } ;
  int                       ordinary = 0 ;

  for (int i = 0 ; i < SchemeCount ; i++)
  {
    const Scheme      &scheme = Schemes [i] ;
    MessagePaneStyle  style = StyleOf (scheme, Defaults ()) ;
    const COLORREF    told [] = { style.Colours [mpkNormal], style.Parts [mppValue], style.Parts [mppOn], style.Parts [mppTitle],
                                  style.Parts [mppQuiet] } ;

    if (MessageContrast (scheme.Text, scheme.Back) >= 10)
    {
      ordinary++ ;
      for (int a = 0 ; a < 5 ; a++)
      {
        for (int b = a + 1 ; b < 5 ; b++)
        {
          CHECK_CONTEXT ("%s: %s is %s and %s is %s", scheme.Name, names [a], Hex (told [a]).c_str (), names [b], Hex (told [b]).c_str ()) ;
          CHECK (Apart (told [a], told [b]) >= 40) ;
        }
      }
      COLORREF value = style.Parts [mppValue] ;
      COLORREF on = style.Parts [mppOn] ;
      COLORREF title = style.Parts [mppTitle] ;
      CHECK_CONTEXT ("%s: a value is %s, on is %s, a title is %s", scheme.Name, Hex (value).c_str (), Hex (on).c_str (), Hex (title).c_str ()) ;
      CHECK (GetBValue (value) > GetGValue (value) && GetGValue (value) > GetRValue (value)) ;
      CHECK (GetGValue (on) > GetRValue (on) && GetGValue (on) > GetBValue (on)) ;
      CHECK (GetBValue (title) > GetRValue (title) && GetRValue (title) > GetGValue (title)) ;
    }
    CHECK_CONTEXT ("%s", scheme.Name) ;
    CHECK_EQ (Hex (style.Parts [mppPlain]), Hex (style.Colours [mpkNormal])) ;
    CHECK_EQ (Hex (style.Parts [mppGood]), Hex (style.Parts [mppOn])) ;
    CHECK_EQ (Hex (style.Parts [mppOff]), Hex (style.Parts [mppQuiet])) ;
    CHECK_EQ (Hex (style.Parts [mppCaution]), Hex (style.Colours [mpkWarning])) ;
    CHECK_EQ (Hex (style.Parts [mppBad]), Hex (style.Colours [mpkError])) ;
  }
  // the first three schemes are the ordinary ones: the checks above were made for them
  CHECK_EQ (ordinary, 3) ;
}

// The keys of the parts' colours in [Messages]: Colour<Part>.
TEST_GROUP (MessagePartKeys)
{
  static const char * const names [mppCount] = { "", "Value", "On", "Off", "Quiet", "Leader", "Title", "Good", "Caution", "Bad" } ;

  for (int p = 0 ; p < mppCount ; p++)
  {
    CHECK_CONTEXT ("part %d", p) ;
    CHECK_EQ (std::string (MessagePartName (p)), std::string (names [p])) ;
  }
  CHECK_CONTEXT ("no part") ;
  CHECK_EQ (std::string (MessagePartName (-1)), std::string ("")) ;
  CHECK_EQ (std::string (MessagePartName (mppCount)), std::string ("")) ;

  TempFolder folder ("msgparts") ;
  if (!CHECK (folder.Ok ()))
    return ;
  std::string file = folder.File ("messages.ini") ;

  // no file: no part has a colour of its own
  MessageSettings s ;
  MessageSettingsRead (file.c_str (), &s) ;
  CHECK_CONTEXT ("no file") ;
  CHECK_EQ (OwnParts (s), std::string ("----------")) ;

  // read: a colour that is understood is the part's, one that is not counts as absent, and plain text has no key
  CHECK (WriteFileBytes (file, "[Messages]\r\n"
                               "ColourValue=#102030\r\n"
                               "ColourOn = #0a0B0c \r\n"
                               "ColourTitle=#ABCDEF\r\n"
                               "ColourBad=#FF0001\r\n"
                               "ColourQuiet=blue\r\n"
                               "ColourOff=#12345\r\n"
                               "ColourLeader=\r\n"
                               "Colour=#112233\r\n"
                               "ColourPlain=#112233\r\n")) ;
  MessageSettingsRead (file.c_str (), &s) ;
  CHECK_CONTEXT ("read") ;
  CHECK_EQ (OwnParts (s), std::string ("-VO---T--B")) ;
  CHECK_EQ (Hex (s.Parts [mppValue]), std::string ("#102030")) ;
  CHECK_EQ (Hex (s.Parts [mppOn]), std::string ("#0A0B0C")) ;
  CHECK_EQ (Hex (s.Parts [mppTitle]), std::string ("#ABCDEF")) ;
  CHECK_EQ (Hex (s.Parts [mppBad]), std::string ("#FF0001")) ;

  // write: a part with a colour of its own has its key, one without has none, and a key that is not the pane's is left
  s.PartSet [mppValue] = false ;
  s.PartSet [mppGood] = true ;
  s.Parts [mppGood] = RGB (1, 2, 3) ;
  s.PartSet [mppLeader] = true ;
  s.Parts [mppLeader] = RGB (255, 128, 0) ;
  s.PartSet [mppCaution] = true ;
  s.Parts [mppCaution] = RGB (200, 100, 0) ;
  s.PartSet [mppPlain] = true ;                     // plain text has no key: nothing is written for it
  s.Parts [mppPlain] = RGB (9, 9, 9) ;
  CHECK_CONTEXT ("write") ;
  CHECK (MessageSettingsWrite (file.c_str (), &s)) ;
  CHECK_EQ (Raw (file, "ColourValue"), std::string ("(absent)")) ;
  CHECK_EQ (Raw (file, "ColourOn"), std::string ("#0A0B0C")) ;
  CHECK_EQ (Raw (file, "ColourOff"), std::string ("(absent)")) ;
  CHECK_EQ (Raw (file, "ColourQuiet"), std::string ("(absent)")) ;
  CHECK_EQ (Raw (file, "ColourLeader"), std::string ("#FF8000")) ;
  CHECK_EQ (Raw (file, "ColourTitle"), std::string ("#ABCDEF")) ;
  CHECK_EQ (Raw (file, "ColourGood"), std::string ("#010203")) ;
  CHECK_EQ (Raw (file, "ColourCaution"), std::string ("#C86400")) ;
  CHECK_EQ (Raw (file, "ColourBad"), std::string ("#FF0001")) ;
  CHECK_EQ (Raw (file, "Colour"), std::string ("#112233")) ;
  CHECK_EQ (Raw (file, "ColourPlain"), std::string ("#112233")) ;

  // and read back
  MessageSettings again ;
  MessageSettingsRead (file.c_str (), &again) ;
  CHECK_CONTEXT ("read back") ;
  CHECK_EQ (OwnParts (again), std::string ("--O--LTGCB")) ;
  for (int p = mppPlain + 1 ; p < mppCount ; p++)
  {
    if (!again.PartSet [p])
      continue ;
    CHECK_CONTEXT ("read back, part %d", p) ;
    CHECK_EQ (Hex (again.Parts [p]), Hex (s.Parts [p])) ;
  }

  // the defaults written: no part keeps a colour of its own
  MessageSettings none = Defaults () ;
  CHECK_CONTEXT ("the defaults written") ;
  CHECK (MessageSettingsWrite (file.c_str (), &none)) ;
  for (int p = mppPlain + 1 ; p < mppCount ; p++)
  {
    CHECK_CONTEXT ("the defaults written, part %d", p) ;
    CHECK_EQ (Raw (file, std::string ("Colour") + names [p]), std::string ("(absent)")) ;
  }
}

// The style made from the settings: a part the user gave a colour has it as given; titles follow the colour of header
// lines; and what is worked out from the colours of the kinds follows the user's colours for those.
TEST_GROUP (MessagePartStyle)
{
  const Scheme      &white = Schemes [0] ;
  MessagePaneStyle  plain = StyleOf (white, Defaults ()) ;

  // a colour of the user's is used as it is, whether it reads or not, and changes no other part
  MessageSettings s = Defaults () ;
  s.PartSet [mppValue] = true ;
  s.Parts [mppValue] = RGB (250, 250, 240) ;
  MessagePaneStyle style = StyleOf (white, s) ;
  CHECK_EQ (Hex (style.Parts [mppValue]), std::string ("#FAFAF0")) ;
  for (int p = mppPlain + 1 ; p < mppCount ; p++)
  {
    if (p == mppValue)
      continue ;
    CHECK_CONTEXT ("with a value colour of the user's, part %d", p) ;
    CHECK_EQ (Hex (style.Parts [p]), Hex (plain.Parts [p])) ;
  }

  // titles: the colour of header lines if the user chose one, and their own before that
  s = Defaults () ;
  s.HeaderColourSet = true ;
  s.HeaderColour = RGB (9, 8, 7) ;
  CHECK_CONTEXT ("a colour for header lines") ;
  CHECK_EQ (Hex (StyleOf (white, s).Parts [mppTitle]), std::string ("#090807")) ;
  s.PartSet [mppTitle] = true ;
  s.Parts [mppTitle] = RGB (4, 5, 6) ;
  CHECK_CONTEXT ("a colour for header lines and one for titles") ;
  CHECK_EQ (Hex (StyleOf (white, s).Parts [mppTitle]), std::string ("#040506")) ;

  // a caution and what is bad follow the user's colours for warnings and errors
  s = Defaults () ;
  s.ColourSet [mpkWarning] = true ;
  s.Colours [mpkWarning] = RGB (200, 100, 0) ;
  s.ColourSet [mpkError] = true ;
  s.Colours [mpkError] = RGB (150, 0, 50) ;
  style = StyleOf (white, s) ;
  CHECK_CONTEXT ("colours of the user's for warnings and errors") ;
  CHECK_EQ (Hex (style.Parts [mppCaution]), std::string ("#C86400")) ;
  CHECK_EQ (Hex (style.Parts [mppBad]), std::string ("#960032")) ;

  // quiet text and the leader are worked out from the user's colour for normal text: both take its hue
  s = Defaults () ;
  s.ColourSet [mpkNormal] = true ;
  s.Colours [mpkNormal] = RGB (0, 0, 128) ;
  style = StyleOf (white, s) ;
  CHECK_CONTEXT ("dark blue text of the user's: plain %s, quiet %s, the leader %s", Hex (style.Parts [mppPlain]).c_str (),
                 Hex (style.Parts [mppQuiet]).c_str (), Hex (style.Parts [mppLeader]).c_str ()) ;
  CHECK_EQ (Hex (style.Parts [mppPlain]), std::string ("#000080")) ;
  CHECK (GetBValue (style.Parts [mppQuiet]) > GetRValue (style.Parts [mppQuiet]) + 20) ;
  CHECK (GetBValue (style.Parts [mppLeader]) > GetRValue (style.Parts [mppLeader]) + 20) ;
  CHECK (MessageContrast (style.Parts [mppQuiet], white.Back) >= MinContrast) ;
}
