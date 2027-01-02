//******************************************************************************
///
/// @file tests/windows/test_settings.cpp
///
/// Tests of the editor's settings text and files in windows/cmedit/settings.cpp.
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
#include "cmedit/menusupport.h"
#include "cmedit/eventhandlers.h"
#include "cmedit/options.h"
#include "cmedit/editorinterface.h"
#include "cmedit/msgsettings.h"
#include "pvedit.h"
#include "pvprefsdata.h"

#include <stdio.h>
#include <map>
#include <string>
#include <vector>

#include "check.h"

// What these groups rely on:
// - settings.h documents each converter on its declaration; the expected values below are worked out from those
//   comments, from the comments in settings.cpp (the escaping rule above EscapeIniText, the colour keys rule above
//   ColoursToIni, the [Display] defaults) and from the format notes in pvedit.ini's own header.
// - Nothing here opens an editor. GetSettings is always called with RestoreFiles false (true would open the files of
//   [Open Files] in editor windows), and with no editor open PutSettings writes an [Open Files] of "CurrentTab=0" only.
//   There is no menu either: every setting has to come, change and go without one.
// - No registry key is written. GetSettings, PutSettings and WriteMigratedSettings read none; MigrateEditorSettings
//   reads with KEY_READ only, and is called only under a key name that does not exist (EditRegistryBase).
// - Every file is made in a folder of its own under the system's temporary folder and removed again. A settings file
//   named pvedit.ini gets a dated copy in backups\ the first time it changes on a day (SettingsFileBackup): that
//   folder is emptied and removed as well. EditSettingsFolder points at the test's folder meanwhile.

extern EditConfigStruct  EditConfig ;
extern HWND              hTabWindow ;
extern CodemaxColors     DefaultColours ;
extern CodemaxFontStyles DefaultFontStyles ;
extern CCodeMax          *Editor ;
extern int               EditorCount ;
extern int               EditDragOffset ;
extern int               EditStartDragOffset ;
extern int               AutoSaveDelay ;
extern int               AutoReload ;
extern bool              CreateBackups ;
extern bool              UndoAfterSave ;
extern int               PrintPointSize, PrintUseBorder, PrintTopMargin, PrintLeftMargin, PrintBottomMargin, PrintRightMargin ;
extern bool              PrintUseColor, PrintUseFancyText, PrintUsePageNumbers, PrintUseDateTime, PrintUseFileName ;
extern bool              PrintMarginUnitsMetric ;
extern CStdString        InitialDir ;
extern CStdString        DocumentsPath ;
extern CStdString        EditIniDir ;
extern CStdStringList    RecentFiles ;
extern CStdStringList    OlderFiles ;

namespace
{

//------------------------------------------------------------------------------------------------------------------------
// helpers

std::string Str (const CStdString &s)
{
  return (std::string ((LPCSTR) s)) ;
}

// a colour as text, formatted here and not by the product: "invalid" or six upper-case hex digits R, G, B
std::string Hex (COLORREF c)
{
  char buffer [32] ;
  if (c == CLR_INVALID)
    return ("invalid") ;
  sprintf (buffer, "%02X%02X%02X", (unsigned) (c & 0xff), (unsigned) ((c >> 8) & 0xff), (unsigned) ((c >> 16) & 0xff)) ;
  return (buffer) ;
}

std::string ReadFileBytes (const std::string &Path)
{
  std::string s ;
  FILE *f = fopen (Path.c_str (), "rb") ;
  if (f == NULL)
    return (s) ;
  char   buffer [4096] ;
  size_t n ;
  while ((n = fread (buffer, 1, sizeof (buffer), f)) > 0)
    s.append (buffer, n) ;
  fclose (f) ;
  return (s) ;
}

bool WriteFileBytes (const std::string &Path, const std::string &Text)
{
  FILE *f = fopen (Path.c_str (), "wb") ;
  if (f == NULL)
    return (false) ;
  bool ok = fwrite (Text.data (), 1, Text.size (), f) == Text.size () ;
  return (fclose (f) == 0 && ok) ;
}

FILETIME WriteTime (const std::string &Path)
{
  WIN32_FILE_ATTRIBUTE_DATA fa ;
  memset (&fa, 0, sizeof (fa)) ;
  GetFileAttributesExA (Path.c_str (), GetFileExInfoStandard, &fa) ;
  return (fa.ftLastWriteTime) ;
}

bool FileExists (const std::string &Path)
{
  return (GetFileAttributesA (Path.c_str ()) != INVALID_FILE_ATTRIBUTES) ;
}

// a section's "key=value" lines (comments left out), joined with " | "
std::string SectionText (const std::string &File, const char *Section)
{
  CEditIni                 ini (File.c_str (), Section) ;
  std::vector<std::string> lines = ini.ReadSection () ;
  std::string              s ;
  for (size_t i = 0 ; i < lines.size () ; i++)
    s += (i > 0 ? " | " : "") + lines [i] ;
  return (s) ;
}

size_t SectionSize (const std::string &File, const char *Section)
{
  CEditIni ini (File.c_str (), Section) ;
  return (ini.ReadSection ().size ()) ;
}

std::string RawValue (const std::string &File, const char *Section, const char *Key)
{
  CEditIni ini (File.c_str (), Section) ;
  return (Str (ini.ReadString (Key, "(absent)"))) ;
}

// A folder of its own under the system's temporary folder. Remove deletes the files in its backups\ subfolder (the
// dated copies SettingsFileBackup makes) and in the folder itself, one by one, then the two empty folders.
class TempFolder
{
public:
  explicit TempFolder (const char *Tag) : m_Ok (false), m_Removed (false)
  {
    static int counter ;
    char       base [MAX_PATH] ;
    char       name [MAX_PATH + 128] ;

    DWORD n = GetTempPathA (sizeof (base), base) ;
    if (n == 0 || n >= sizeof (base))
      return ;
    sprintf (name, "%spovwintests-%s-%lu-%lu-%d", base, Tag, (unsigned long) GetCurrentProcessId (),
             (unsigned long) GetTickCount (), ++counter) ;
    m_Ok = CreateDirectoryA (name, NULL) != 0 ;
    m_Path = std::string (name) + "\\" ;
    m_Removed = !m_Ok ;
  }

  ~TempFolder ()
  {
    Remove () ;
  }

  bool Ok (void) const { return (m_Ok) ; }
  const std::string& Path (void) const { return (m_Path) ; }
  std::string File (const char *Name) const { return (m_Path + Name) ; }

  bool Remove (void)
  {
    if (m_Removed)
      return (true) ;
    m_Removed = true ;
    std::string backups = m_Path + "backups\\" ;
    DeleteFilesIn (backups) ;
    RemoveDirectoryA ((m_Path + "backups").c_str ()) ;
    DeleteFilesIn (m_Path) ;
    return (RemoveDirectoryA (m_Path.substr (0, m_Path.size () - 1).c_str ()) != 0) ;
  }

private:
  static void DeleteFilesIn (const std::string &Folder)
  {
    WIN32_FIND_DATAA         fd ;
    std::vector<std::string> names ;
    HANDLE h = FindFirstFileA ((Folder + "*").c_str (), &fd) ;
    if (h == INVALID_HANDLE_VALUE)
      return ;
    do
      if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0)
        names.push_back (fd.cFileName) ;
    while (FindNextFileA (h, &fd)) ;
    FindClose (h) ;
    for (size_t i = 0 ; i < names.size () ; i++)
      DeleteFileA ((Folder + names [i]).c_str ()) ;
  }

  std::string m_Path ;
  bool        m_Ok ;
  bool        m_Removed ;
} ;

// A registry key name under HKEY_CURRENT_USER that does not exist, for EditRegistryBase
std::string NoSuchKey (void)
{
  char name [128] ;
  sprintf (name, "Software\\POV-Ray-Tests-NoSuchKey-%lu-%lu", (unsigned long) GetCurrentProcessId (), (unsigned long) GetTickCount ()) ;
  return (name) ;
}

bool KeyExists (const std::string &Name)
{
  HKEY key ;
  if (RegOpenKeyExA (HKEY_CURRENT_USER, Name.c_str (), 0, KEY_READ, &key) != ERROR_SUCCESS)
    return (false) ;
  RegCloseKey (key) ;
  return (true) ;
}

std::vector<std::string> ListItems (CStdStringList &List)
{
  std::vector<std::string> items ;
  for (int i = 0 ; i < List.ItemCount () ; i++)
    items.push_back (Str (List [i])) ;
  return (items) ;
}

void SetList (CStdStringList &List, const std::vector<std::string> &Items)
{
  List.Clear () ;
  for (size_t i = 0 ; i < Items.size () ; i++)
    List.AppendItem (Items [i].c_str ()) ;
}

// Every global that GetSettings, PutSettings or the tests change, saved when made and put back when destroyed (also on
// a group's early return).
class SavedState
{
public:
  SavedState ()
  {
    m_Config = EditConfig ;
    m_RegistryBase = EditRegistryBase ;
    m_SettingsFolder = EditSettingsFolder ;
    m_IniDir = EditIniDir ;
    m_Documents = DocumentsPath ;
    m_Initial = InitialDir ;
    m_NoRestore = EditNoRestore ;
    m_NoEarlier = EditNoEarlierInstallation ;
    m_Drag = EditDragOffset ;
    m_StartDrag = EditStartDragOffset ;
    m_AutoSave = AutoSaveDelay ;
    m_Reload = AutoReload ;
    m_Backups = CreateBackups ;
    m_UndoSave = UndoAfterSave ;
    m_ParseMessages = ShowParseMessages ;
    m_ErrorFile = AutoLoadErrorFile ;
    m_BeyondEOL = CursorBeyondEOL ;
    m_MultiLine = GetMultiLineTabs () ;
    m_PrintInts [0] = PrintPointSize ;
    m_PrintInts [1] = PrintUseBorder ;
    m_PrintInts [2] = PrintTopMargin ;
    m_PrintInts [3] = PrintLeftMargin ;
    m_PrintInts [4] = PrintBottomMargin ;
    m_PrintInts [5] = PrintRightMargin ;
    m_PrintBools [0] = PrintUseColor ;
    m_PrintBools [1] = PrintUseFancyText ;
    m_PrintBools [2] = PrintUsePageNumbers ;
    m_PrintBools [3] = PrintUseDateTime ;
    m_PrintBools [4] = PrintUseFileName ;
    m_PrintBools [5] = PrintMarginUnitsMetric ;
    m_Recent = ListItems (RecentFiles) ;
    m_Older = ListItems (OlderFiles) ;
    m_FindMru = CCodeMax::GetFindReplaceMRUList (true) ;
    m_ReplaceMru = CCodeMax::GetFindReplaceMRUList (false) ;
  }

  ~SavedState ()
  {
    EditConfig = m_Config ;
    EditRegistryBase = m_RegistryBase ;
    EditSettingsFolder = m_SettingsFolder ;
    EditIniDir = m_IniDir ;
    DocumentsPath = m_Documents ;
    InitialDir = m_Initial ;
    EditNoRestore = m_NoRestore ;
    EditNoEarlierInstallation = m_NoEarlier ;
    EditDragOffset = m_Drag ;
    EditStartDragOffset = m_StartDrag ;
    AutoSaveDelay = m_AutoSave ;
    AutoReload = m_Reload ;
    CreateBackups = m_Backups ;
    UndoAfterSave = m_UndoSave ;
    ShowParseMessages = m_ParseMessages ;
    AutoLoadErrorFile = m_ErrorFile ;
    CursorBeyondEOL = m_BeyondEOL ;
    SetMultiLineTabs (m_MultiLine) ;
    PrintPointSize = m_PrintInts [0] ;
    PrintUseBorder = m_PrintInts [1] ;
    PrintTopMargin = m_PrintInts [2] ;
    PrintLeftMargin = m_PrintInts [3] ;
    PrintBottomMargin = m_PrintInts [4] ;
    PrintRightMargin = m_PrintInts [5] ;
    PrintUseColor = m_PrintBools [0] ;
    PrintUseFancyText = m_PrintBools [1] ;
    PrintUsePageNumbers = m_PrintBools [2] ;
    PrintUseDateTime = m_PrintBools [3] ;
    PrintUseFileName = m_PrintBools [4] ;
    PrintMarginUnitsMetric = m_PrintBools [5] ;
    SetList (RecentFiles, m_Recent) ;
    SetList (OlderFiles, m_Older) ;
    CCodeMax::SetFindReplaceMRUList (m_FindMru, true) ;
    CCodeMax::SetFindReplaceMRUList (m_ReplaceMru, false) ;
  }

private:
  EditConfigStruct         m_Config ;
  CStdString               m_RegistryBase ;
  CStdString               m_SettingsFolder ;
  CStdString               m_IniDir ;
  CStdString               m_Documents ;
  CStdString               m_Initial ;
  bool                     m_NoRestore ;
  bool                     m_NoEarlier ;
  int                      m_Drag ;
  int                      m_StartDrag ;
  int                      m_AutoSave ;
  int                      m_Reload ;
  bool                     m_Backups ;
  bool                     m_UndoSave ;
  bool                     m_ParseMessages ;
  bool                     m_ErrorFile ;
  bool                     m_BeyondEOL ;
  bool                     m_MultiLine ;
  int                      m_PrintInts [6] ;
  bool                     m_PrintBools [6] ;
  std::vector<std::string> m_Recent ;
  std::vector<std::string> m_Older ;
  CStdString               m_FindMru ;
  CStdString               m_ReplaceMru ;
} ;

// the groups that read or write settings files need no editor open: with one, PutSettings would write its tab
bool NoEditorOpen (void)
{
  return (CHECK_EQ (EditorCount, 0) && CHECK (Editor == NULL)) ;
}

// The CodemaxColors members in declaration order, and the key names settings.h promises for them ("the
// CodemaxColors member names, in order"), written here from the struct in cscintilla.h.
COLORREF CodemaxColors::* const ColourMembers [] =
{
  &CodemaxColors::WindowBackground, &CodemaxColors::LeftMarginBackground, &CodemaxColors::BookmarkForeground,
  &CodemaxColors::BookmarkBackground, &CodemaxColors::TextForeground, &CodemaxColors::TextBackground,
  &CodemaxColors::NumberForeground, &CodemaxColors::NumberBackground, &CodemaxColors::KeywordForeground,
  &CodemaxColors::KeywordBackground, &CodemaxColors::OperatorForeground, &CodemaxColors::OperatorBackground,
  &CodemaxColors::ScopeKeywordForeground, &CodemaxColors::ScopeKeywordBackground, &CodemaxColors::CommentForeground,
  &CodemaxColors::CommentBackground, &CodemaxColors::StringForeground, &CodemaxColors::StringBackground,
  &CodemaxColors::TagTextForeground, &CodemaxColors::TagTextBackground, &CodemaxColors::TagEntityForeground,
  &CodemaxColors::TagEntityBackground, &CodemaxColors::TagElementNameForeground, &CodemaxColors::TagElementNameBackground,
  &CodemaxColors::TagAttributeNameForeground, &CodemaxColors::TagAttributeNameBackground, &CodemaxColors::LineNumberForeground,
  &CodemaxColors::LineNumberBackground, &CodemaxColors::HDividerLines, &CodemaxColors::VDividerLines,
  &CodemaxColors::HighlightedLine
} ;

const char * const ColourMemberNames [] =
{
  "WindowBackground", "LeftMarginBackground", "BookmarkForeground", "BookmarkBackground", "TextForeground",
  "TextBackground", "NumberForeground", "NumberBackground", "KeywordForeground", "KeywordBackground",
  "OperatorForeground", "OperatorBackground", "ScopeKeywordForeground", "ScopeKeywordBackground", "CommentForeground",
  "CommentBackground", "StringForeground", "StringBackground", "TagTextForeground", "TagTextBackground",
  "TagEntityForeground", "TagEntityBackground", "TagElementNameForeground", "TagElementNameBackground",
  "TagAttributeNameForeground", "TagAttributeNameBackground", "LineNumberForeground", "LineNumberBackground",
  "HDividerLines", "VDividerLines", "HighlightedLine"
} ;

const int MemberColours = (int) (sizeof (ColourMembers) / sizeof (ColourMembers [0])) ;
const int BlobColours = 31 ;                        // the registry blob's colours: the first 31 members (cscintilla.h)

BYTE CodemaxFontStyles::* const StyleMembers [] =
{
  &CodemaxFontStyles::Text, &CodemaxFontStyles::Number, &CodemaxFontStyles::Keyword, &CodemaxFontStyles::Operator,
  &CodemaxFontStyles::ScopeKeyword, &CodemaxFontStyles::Comment, &CodemaxFontStyles::String, &CodemaxFontStyles::TagText,
  &CodemaxFontStyles::TagEntity, &CodemaxFontStyles::TagElementName, &CodemaxFontStyles::TagAttributeName,
  &CodemaxFontStyles::LineNumber
} ;

const char * const StyleMemberNames [] =
{
  "Text", "Number", "Keyword", "Operator", "ScopeKeyword", "Comment", "String", "TagText", "TagEntity",
  "TagElementName", "TagAttributeName", "LineNumber"
} ;

const int MemberStyles = (int) (sizeof (StyleMembers) / sizeof (StyleMembers [0])) ;

// the style words of pvedit.ini's header, by CODEMAX_FONT_* value
const char * const StyleWords [] = { "normal", "bold", "italic", "bold italic", "underline" } ;

// [Display]: the flags in the order of the keys, then the three numbers
struct DisplayBool { const char *Name ; bool EditDisplay::*Field ; } ;
const DisplayBool DisplayBools [] =
{
  { "BraceHighlight",       &EditDisplay::BraceHighlight },
  { "ShowErrorText",        &EditDisplay::ShowErrorText },
  { "LineNumbers",          &EditDisplay::LineNumbers },
  { "FoldMargin",           &EditDisplay::FoldMargin },
  { "HighlightCurrentLine", &EditDisplay::HighlightCurrentLine },
  { "IndentGuides",         &EditDisplay::IndentGuides },
  { "WordWrap",             &EditDisplay::WordWrap },
  { "HighlightOccurrences", &EditDisplay::HighlightOccurrences },
  { "ChangeHistory",        &EditDisplay::ChangeHistory },
  { "ShowLineEnds",         &EditDisplay::ShowLineEnds },
  { "CompleteIdentifiers",  &EditDisplay::CompleteIdentifiers },
} ;
const int DisplayBoolCount = (int) (sizeof (DisplayBools) / sizeof (DisplayBools [0])) ;

struct DisplayInt { const char *Name ; int EditDisplay::*Field ; } ;
const DisplayInt DisplayInts [] =
{
  { "Zoom",        &EditDisplay::Zoom },
  { "Technology",  &EditDisplay::Technology },
  { "RegexSyntax", &EditDisplay::RegexSyntax },
} ;

// the [Display] defaults as the comment above SetDefaultDisplay and the struct's comment in cscintilla.h state them:
// everything off except the brace highlight and the error text, no zoom, GDI, the basic regular expressions
EditDisplay DocumentedDisplayDefaults (void)
{
  EditDisplay d ;
  memset (&d, 0, sizeof (d)) ;
  d.BraceHighlight = true ;
  d.ShowErrorText = true ;
  d.Zoom = 0 ;
  d.Technology = 0 ;
  d.RegexSyntax = rsBasic ;
  return (d) ;
}

// "" when equal, else the first field that differs with both values
std::string DisplayDifference (const EditDisplay &Got, const EditDisplay &Want)
{
  char buffer [128] ;
  for (int i = 0 ; i < DisplayBoolCount ; i++)
    if (Got.*DisplayBools [i].Field != Want.*DisplayBools [i].Field)
    {
      sprintf (buffer, "%s: got %d, want %d", DisplayBools [i].Name, (int) (Got.*DisplayBools [i].Field), (int) (Want.*DisplayBools [i].Field)) ;
      return (buffer) ;
    }
  for (int i = 0 ; i < 3 ; i++)
    if (Got.*DisplayInts [i].Field != Want.*DisplayInts [i].Field)
    {
      sprintf (buffer, "%s: got %d, want %d", DisplayInts [i].Name, Got.*DisplayInts [i].Field, Want.*DisplayInts [i].Field) ;
      return (buffer) ;
    }
  return ("") ;
}

LegacyValue Dword (DWORD d)
{
  LegacyValue v ;
  v.Type = REG_DWORD ;
  v.Data.assign ((const char *) &d, sizeof (d)) ;
  return (v) ;
}

LegacyValue Sz (const char *s, DWORD Type = REG_SZ)
{
  LegacyValue v ;
  v.Type = Type ;
  v.Data = s ;
  return (v) ;
}

LegacyValue Binary (const void *Data, size_t Size)
{
  LegacyValue v ;
  v.Type = REG_BINARY ;
  v.Data.assign ((const char *) Data, Size) ;
  return (v) ;
}

const char HeaderStart [] = "; POV-Ray for Windows editor settings.\r\n" ;

} // namespace

//------------------------------------------------------------------------------------------------------------------------
// LogFontHeightToCentiPoints (settings.h): a LOGFONT height written by a DPI-unaware program is in 96-DPI pixels, and
// the size in hundredths of a point is |h| * 7200 / 96, that is 75 * |h| (72 points per inch, 96 pixels per inch).
// The sign only says cell height or character height and is ignored.

TEST_GROUP (SettingsLogFontHeight)
{
  static const struct { LONG Height ; int Expected ; } cases [] =
  {
    {     -11,      825 },      // beta 2's default: 8.25 pt
    {      11,      825 },
    {     -13,      975 },
    {     -16,     1200 },
    {      16,     1200 },
    {      -8,      600 },
    {     -12,      900 },
    {     -24,     1800 },
    {       0,        0 },
    {      -1,       75 },
    {       1,       75 },
    {    -533,    39975 },      // just under the 400 pt that CentiPointsFromText takes
    {   40000,  3000000 },
    { -300000, 22500000 },      // a corrupt registry value: the result still fits an int
  } ;
  for (size_t i = 0 ; i < sizeof (cases) / sizeof (cases [0]) ; i++)
  {
    CHECK_CONTEXT ("height %ld", (long) cases [i].Height) ;
    CHECK_EQ (LogFontHeightToCentiPoints (cases [i].Height), cases [i].Expected) ;
  }
}

//------------------------------------------------------------------------------------------------------------------------
// CentiPointsToText / CentiPointsFromText (settings.h): hundredths of a point as a point size without trailing zeros
// ("8.25", "12", "8.5"); reading takes a decimal point size, and gives the default when the text is unreadable or the
// size is out of range. The range is 1 to 400 points (pvedit.ini's [Font] Size; settings.cpp).

TEST_GROUP (SettingsCentiPointsText)
{
  static const struct { int Centi ; const char *Text ; } toText [] =
  {
    {   825, "8.25" }, {  1200, "12"   }, {   850, "8.5"  }, {   975, "9.75" }, {   805, "8.05" },
    {  1050, "10.5" }, {  1005, "10.05"}, {   100, "1"    }, {   101, "1.01" }, {   110, "1.1"  },
    {   199, "1.99" }, {     1, "0.01" }, {    10, "0.1"  }, {    99, "0.99" }, {     0, "0"    },
    {  2500, "25"   }, { 40000, "400"  },
  } ;
  for (size_t i = 0 ; i < sizeof (toText) / sizeof (toText [0]) ; i++)
  {
    CHECK_CONTEXT ("CentiPointsToText (%d)", toText [i].Centi) ;
    CHECK_EQ (Str (CentiPointsToText (toText [i].Centi)), std::string (toText [i].Text)) ;
  }

  static const struct { const char *Text ; int Expected ; } fromText [] =
  {
    { "8.25",   825 }, { "12",    1200 }, { "8.5",    850 }, { "8.05",   805 }, { "10.5",  1050 },
    { "9.75",   975 }, { "1",      100 }, { "1.0",    100 }, { "12.000",1200 }, { "400", 40000 },
    { "400.0",40000 }, { " 9",     900 },
    { "0.99",   777 },                      // below 1 pt
    { "0",      777 }, { "-8",     777 },
    { "400.5",  777 }, { "1000",   777 },   // above 400 pt
    { "abc",    777 }, { "",       777 }, { ".",      777 }, { "pt",     777 },
  } ;
  for (size_t i = 0 ; i < sizeof (fromText) / sizeof (fromText [0]) ; i++)
  {
    CHECK_CONTEXT ("CentiPointsFromText (\"%s\", 777)", fromText [i].Text) ;
    CHECK_EQ (CentiPointsFromText (fromText [i].Text, 777), fromText [i].Expected) ;
  }
  CHECK_CONTEXT ("CentiPointsFromText (NULL, 777)") ;
  CHECK_EQ (CentiPointsFromText (NULL, 777), 777) ;

  // every size from 1 to 400 pt in hundredths comes back from its own text
  int mismatches = 0 ;
  int first = 0 ;
  for (int c = 100 ; c <= 40000 ; c++)
    if (CentiPointsFromText (CentiPointsToText (c), -1) != c && mismatches++ == 0)
      first = c ;
  CHECK_CONTEXT ("round trip 100 to 40000: first mismatch at %d", first) ;
  CHECK_EQ (mismatches, 0) ;

  // and the canonical texts come back from their sizes
  for (size_t i = 0 ; i < sizeof (toText) / sizeof (toText [0]) ; i++)
  {
    if (toText [i].Centi < 100)
      continue ;
    CHECK_CONTEXT ("text round trip \"%s\"", toText [i].Text) ;
    CHECK_EQ (Str (CentiPointsToText (CentiPointsFromText (toText [i].Text, -1))), std::string (toText [i].Text)) ;
  }
}

//------------------------------------------------------------------------------------------------------------------------
// ColourToText / ColourFromText (settings.h, pvedit.ini's header): "#RRGGBB", or empty for the Windows default colour
// (CLR_INVALID). Reading skips leading spaces; empty text is CLR_INVALID; anything that is not '#' and six hex digits
// is unreadable and gives the default.

TEST_GROUP (SettingsColourText)
{
  static const struct { COLORREF Colour ; const char *Text ; } toText [] =
  {
    { RGB (0, 0, 0),             "#000000" },
    { RGB (255, 255, 255),       "#FFFFFF" },
    { RGB (0x12, 0x34, 0x56),    "#123456" },
    { RGB (255, 128, 0),         "#FF8000" },
    { RGB (0, 128, 128),         "#008080" },
    { RGB (1, 2, 3),             "#010203" },
    { RGB (0xAB, 0xCD, 0xEF),    "#ABCDEF" },
    { CLR_INVALID,               ""        },
  } ;
  for (size_t i = 0 ; i < sizeof (toText) / sizeof (toText [0]) ; i++)
  {
    CHECK_CONTEXT ("ColourToText (%s)", Hex (toText [i].Colour).c_str ()) ;
    CHECK_EQ (Str (ColourToText (toText [i].Colour)), std::string (toText [i].Text)) ;
  }

  const COLORREF def = RGB (9, 9, 9) ;
  static const struct { const char *Text ; COLORREF Expected ; bool Default ; } fromText [] =
  {
    { "#FF8000",     RGB (255, 128, 0),       false },
    { "#ff8000",     RGB (255, 128, 0),       false },     // hex digits in either case
    { "#000000",     RGB (0, 0, 0),           false },
    { "#FFFFFF",     RGB (255, 255, 255),     false },
    { "#123456",     RGB (0x12, 0x34, 0x56),  false },
    { "  #00FF00",   RGB (0, 255, 0),         false },     // leading spaces skipped
    { "",            CLR_INVALID,             false },     // empty: the Windows default colour
    { "   ",         CLR_INVALID,             false },
    { "red",         0,                       true  },
    { "FF8000",      0,                       true  },     // no '#'
    { "#FF800",      0,                       true  },     // five digits
    { "#FF80001",    0,                       true  },     // seven digits
    { "#GG0000",     0,                       true  },
    { "#",           0,                       true  },
    { "#12 456",     0,                       true  },
    { "#-00001",     0,                       true  },     // a sign is not a hex digit
    { "#0x1234",     0,                       true  },     // nor is a C prefix
  } ;
  for (size_t i = 0 ; i < sizeof (fromText) / sizeof (fromText [0]) ; i++)
  {
    CHECK_CONTEXT ("ColourFromText (\"%s\", 090909)", fromText [i].Text) ;
    CHECK_EQ (Hex (ColourFromText (fromText [i].Text, def)), Hex (fromText [i].Default ? def : fromText [i].Expected)) ;
  }

  // every level of each channel, and a spread of mixed colours, come back from their text
  int mismatches = 0 ;
  COLORREF first = 0 ;
  for (int v = 0 ; v < 256 ; v++)
  {
    COLORREF c [4] = { RGB (v, 0, 0), RGB (0, v, 0), RGB (0, 0, v), RGB (v, (v * 37) & 0xff, (v * 101 + 7) & 0xff) } ;
    for (int k = 0 ; k < 4 ; k++)
      if (ColourFromText (ColourToText (c [k]), def) != c [k] && mismatches++ == 0)
        first = c [k] ;
  }
  CHECK_CONTEXT ("colour round trip: first mismatch %s", Hex (first).c_str ()) ;
  CHECK_EQ (mismatches, 0) ;
  CHECK_CONTEXT ("CLR_INVALID round trip") ;
  CHECK_EQ (Hex (ColourFromText (ColourToText (CLR_INVALID), def)), Hex (CLR_INVALID)) ;
  for (size_t i = 0 ; i < sizeof (toText) / sizeof (toText [0]) ; i++)
  {
    CHECK_CONTEXT ("text round trip \"%s\"", toText [i].Text) ;
    CHECK_EQ (Str (ColourToText (ColourFromText (toText [i].Text, def))), std::string (toText [i].Text)) ;
  }
}

//------------------------------------------------------------------------------------------------------------------------
// FontStyleToText / FontStyleFromText (settings.h, pvedit.ini's header): the CODEMAX_FONT_* values 0 to 4 as "normal",
// "bold", "italic", "bold italic" and "underline"; any other value writes as "normal". Reading ignores case and the
// spaces around the word; any other text gives the default.

TEST_GROUP (SettingsFontStyleText)
{
  static const struct { int Style ; const char *Text ; } toText [] =
  {
    { CODEMAX_FONT_NORMAL,     "normal" },
    { CODEMAX_FONT_BOLD,       "bold" },
    { CODEMAX_FONT_ITALIC,     "italic" },
    { CODEMAX_FONT_BOLDITALIC, "bold italic" },
    { CODEMAX_FONT_UNDERLINE,  "underline" },
    { -1,                      "normal" },
    { 5,                       "normal" },
    { 255,                     "normal" },
  } ;
  for (size_t i = 0 ; i < sizeof (toText) / sizeof (toText [0]) ; i++)
  {
    CHECK_CONTEXT ("FontStyleToText (%d)", toText [i].Style) ;
    CHECK_EQ (Str (FontStyleToText (toText [i].Style)), std::string (toText [i].Text)) ;
  }

  static const struct { const char *Text ; int Expected ; } fromText [] =
  {
    { "normal",       CODEMAX_FONT_NORMAL },
    { "bold",         CODEMAX_FONT_BOLD },
    { "italic",       CODEMAX_FONT_ITALIC },
    { "bold italic",  CODEMAX_FONT_BOLDITALIC },
    { "underline",    CODEMAX_FONT_UNDERLINE },
    { "BOLD",         CODEMAX_FONT_BOLD },
    { "Bold Italic",  CODEMAX_FONT_BOLDITALIC },
    { " italic ",     CODEMAX_FONT_ITALIC },
    { "UnderLine",    CODEMAX_FONT_UNDERLINE },
    { "Normal",       CODEMAX_FONT_NORMAL },
    { "bold  italic", 9 },
    { "bolditalic",   9 },
    { "italic bold",  9 },
    { "",             9 },
    { "1",            9 },
    { "heavy",        9 },
  } ;
  for (size_t i = 0 ; i < sizeof (fromText) / sizeof (fromText [0]) ; i++)
  {
    CHECK_CONTEXT ("FontStyleFromText (\"%s\", 9)", fromText [i].Text) ;
    CHECK_EQ (FontStyleFromText (fromText [i].Text, 9), fromText [i].Expected) ;
  }

  for (int s = CODEMAX_FONT_NORMAL ; s <= CODEMAX_FONT_UNDERLINE ; s++)
  {
    CHECK_CONTEXT ("round trip %d", s) ;
    CHECK_EQ (FontStyleFromText (FontStyleToText (s), 9), s) ;
  }
}

//------------------------------------------------------------------------------------------------------------------------
// EscapeIniText / UnescapeIniText (the comment above EscapeIniText): '\' becomes "\\", a line break "\n", a carriage
// return "\r", and a space, tab or quote (either kind) at either end of the value "\xHH"; everything else is kept.
// Unescaping reads "\n", "\r", "\xHH" (two hex digits) and gives any other escaped character as itself; a lone '\'
// at the end stays. The point of it: the profile API keeps the escaped value intact, which a file round trip checks.

TEST_GROUP (SettingsEscapeIniText)
{
  static const struct { const char *Text ; const char *Escaped ; } escapes [] =
  {
    { "",                                        "" },
    { "sphere",                                  "sphere" },
    { "a b",                                     "a b" },
    { " a",                                      "\\x20a" },
    { "a ",                                      "a\\x20" },
    { " ",                                       "\\x20" },
    { "  ",                                      "\\x20\\x20" },
    { "\"str\"",                                 "\\x22str\\x22" },
    { "'c'",                                     "\\x27c\\x27" },
    { "\ta\t",                                   "\\x09a\\x09" },
    { "a\"b",                                    "a\"b" },          // a quote inside is kept
    { "a\tb",                                    "a\tb" },
    { "a\\b",                                    "a\\\\b" },
    { "\\",                                      "\\\\" },
    { "a\nb",                                    "a\\nb" },
    { "a\r\nb",                                  "a\\r\\nb" },
    { "\n",                                      "\\n" },
    { "x\\n",                                    "x\\\\n" },        // a backslash and an n, not a line break
    { "sphere\n box\n\"str\"\nback\\slash ",     "sphere\\n box\\n\"str\"\\nback\\\\slash\\x20" },
    { "\xE9t\xE9",                               "\xE9t\xE9" },
  } ;
  for (size_t i = 0 ; i < sizeof (escapes) / sizeof (escapes [0]) ; i++)
  {
    CHECK_CONTEXT ("EscapeIniText, row %d", (int) i) ;
    CHECK_EQ (Str (EscapeIniText (escapes [i].Text)), std::string (escapes [i].Escaped)) ;
    CHECK_CONTEXT ("UnescapeIniText (EscapeIniText), row %d", (int) i) ;
    CHECK_EQ (Str (UnescapeIniText (EscapeIniText (escapes [i].Text))), std::string (escapes [i].Text)) ;
    // what the profile API would change: no line break, and no space, tab or quote at either end
    std::string e = Str (EscapeIniText (escapes [i].Text)) ;
    bool safe = e.find_first_of ("\r\n") == std::string::npos &&
                (e.empty () || (strchr (" \t\"'", e [0]) == NULL && strchr (" \t\"'", e [e.size () - 1]) == NULL)) ;
    CHECK_CONTEXT ("escaped text safe for the profile API, row %d", (int) i) ;
    CHECK (safe) ;
  }

  static const struct { const char *Escaped ; const char *Text ; } unescapes [] =
  {
    { "",           "" },
    { "plain",      "plain" },
    { "\\x20a",     " a" },
    { "a\\x20",     "a " },
    { "\\x22q\\x22", "\"q\"" },
    { "\\x27",      "'" },
    { "\\x09",      "\t" },
    { "\\x41",      "A" },
    { "\\x4a",      "J" },           // lower-case hex digits
    { "a\\\\b",     "a\\b" },
    { "a\\nb",      "a\nb" },
    { "a\\rb",      "a\rb" },
    { "\\\\n",      "\\n" },         // an escaped backslash, then a plain n
    { "\\q",        "q" },           // any other escaped character as itself
    { "a\\",        "a\\" },         // a lone backslash at the end stays
    { "\\x2",       "x2" },          // one hex digit is not an \xHH escape
    { "\\xZZ",      "xZZ" },
  } ;
  for (size_t i = 0 ; i < sizeof (unescapes) / sizeof (unescapes [0]) ; i++)
  {
    CHECK_CONTEXT ("UnescapeIniText (\"%s\")", unescapes [i].Escaped) ;
    CHECK_EQ (Str (UnescapeIniText (unescapes [i].Escaped)), std::string (unescapes [i].Text)) ;
  }

  // through a real file: written escaped with the profile API, read back and unescaped, each text is unchanged (the
  // non-ASCII row is left out: its bytes depend on the code page, not on the escaping)
  TempFolder folder ("escape") ;
  if (!CHECK (folder.Ok ()))
    return ;
  std::string file = folder.File ("escape.ini") ;
  {
    CEditIni ini (file.c_str (), "Test") ;
    for (size_t i = 0 ; i + 1 < sizeof (escapes) / sizeof (escapes [0]) ; i++)
    {
      char key [16] ;
      sprintf (key, "K%d", (int) i) ;
      ini.WriteString (key, EscapeIniText (escapes [i].Text)) ;
    }
    CHECK_CONTEXT ("file writes") ;
    CHECK_EQ (ini.m_Failures, 0) ;
  }
  for (size_t i = 0 ; i + 1 < sizeof (escapes) / sizeof (escapes [0]) ; i++)
  {
    char key [16] ;
    sprintf (key, "K%d", (int) i) ;
    CEditIni ini (file.c_str (), "Test") ;
    CHECK_CONTEXT ("file round trip, row %d", (int) i) ;
    CHECK_EQ (Str (UnescapeIniText (ini.ReadString (key, "(absent)"))), std::string (escapes [i].Text)) ;
  }
  CHECK_CONTEXT ("temporary folder removed") ;
  CHECK (folder.Remove ()) ;
}

//------------------------------------------------------------------------------------------------------------------------
// The key tables (settings.h): one [Colours] key per CodemaxColors member, named after it and in its order (31: the
// colours of the old registry blob), one [Styles] key per CodemaxFontStyles member (12). Out-of-range indexes give "".
// ColoursToIni writes all 31 keys (empty when unset); StylesToIni writes all 12. Reading, a missing key gives the
// default passed in, an empty colour CLR_INVALID, an unreadable value the default.

TEST_GROUP (SettingsColoursStylesIni)
{
  CHECK_CONTEXT ("counts") ;
  CHECK_EQ (ColourCount (), MemberColours) ;
  CHECK_EQ ((size_t) ColourCount (), sizeof (CodemaxColors) / sizeof (COLORREF)) ;
  CHECK_EQ (FontStyleCount (), MemberStyles) ;
  CHECK_EQ ((size_t) FontStyleCount (), sizeof (CodemaxFontStyles)) ;
  for (int i = 0 ; i < MemberColours ; i++)
  {
    CHECK_CONTEXT ("ColourName (%d)", i) ;
    CHECK_EQ (std::string (ColourName (i)), std::string (ColourMemberNames [i])) ;
  }
  for (int i = 0 ; i < MemberStyles ; i++)
  {
    CHECK_CONTEXT ("FontStyleName (%d)", i) ;
    CHECK_EQ (std::string (FontStyleName (i)), std::string (StyleMemberNames [i])) ;
  }
  CHECK_CONTEXT ("names out of range") ;
  CHECK_EQ (std::string (ColourName (-1)), std::string ("")) ;
  CHECK_EQ (std::string (ColourName (MemberColours)), std::string ("")) ;
  CHECK_EQ (std::string (FontStyleName (-1)), std::string ("")) ;
  CHECK_EQ (std::string (FontStyleName (MemberStyles)), std::string ("")) ;

  TempFolder folder ("colours") ;
  if (!CHECK (folder.Ok ()))
    return ;
  std::string none = folder.File ("absent.ini") ;   // never made: HasValue finds nothing in it

  // all unset, no file: the 31 keys, empty
  {
    CodemaxColors c ;
    memset (&c, 0xff, sizeof (c)) ;
    std::map<std::string, std::string> written ;
    CEditIni ini (none.c_str (), "Editor") ;
    ini.m_Capture = &written ;
    ColoursToIni (&c, &ini) ;
    CHECK_CONTEXT ("ColoursToIni, all unset, no file") ;
    CHECK_EQ (written.size (), (size_t) BlobColours) ;
    for (int i = 0 ; i < MemberColours ; i++)
    {
      CHECK_CONTEXT ("ColoursToIni, all unset, no file: %s", ColourMemberNames [i]) ;
      std::map<std::string, std::string>::const_iterator it = written.find (std::string ("Colours/") + ColourMemberNames [i]) ;
      CHECK (it != written.end () && it->second.empty ()) ;
    }
  }

  // each member set to a colour of its own: all 31 keys, each under the member's name
  {
    CodemaxColors c ;
    for (int i = 0 ; i < MemberColours ; i++)
      c.*ColourMembers [i] = RGB (i * 7 + 1, 200 - i * 3, i * 5 + 9) ;
    std::map<std::string, std::string> written ;
    CEditIni ini (none.c_str (), "Editor") ;
    ini.m_Capture = &written ;
    ColoursToIni (&c, &ini) ;
    CHECK_CONTEXT ("ColoursToIni, all set") ;
    CHECK_EQ (written.size (), (size_t) MemberColours) ;
    for (int i = 0 ; i < MemberColours ; i++)
    {
      CHECK_CONTEXT ("ColoursToIni, all set: %s", ColourMemberNames [i]) ;
      CHECK_EQ (written [std::string ("Colours/") + ColourMemberNames [i]], "#" + Hex (RGB (i * 7 + 1, 200 - i * 3, i * 5 + 9))) ;
    }
  }

  // the same through real writes: 31 keys
  {
    std::string file = folder.File ("keys.ini") ;
    CodemaxColors c ;
    memset (&c, 0xff, sizeof (c)) ;
    CEditIni ini (file.c_str (), "Editor") ;
    ColoursToIni (&c, &ini) ;
    CHECK_CONTEXT ("[Colours] in a file: all unset") ;
    CHECK_EQ (SectionSize (file, "Colours"), (size_t) BlobColours) ;
    CHECK_EQ (ini.m_Failures, 0) ;
  }

  // ColoursFromIni: missing -> the default passed in, empty -> CLR_INVALID, unreadable -> default, good -> the colour
  {
    std::string file = folder.File ("read.ini") ;
    CHECK (WriteFileBytes (file, "[Colours]\r\nTextForeground=#102030\r\nKeywordForeground=\r\nNumberForeground=red\r\n")) ;
    CodemaxColors defaults ;
    for (int i = 0 ; i < MemberColours ; i++)
      defaults.*ColourMembers [i] = RGB (i, i, i) ;
    CodemaxColors got ;
    memset (&got, 0x55, sizeof (got)) ;
    CEditIni ini (file.c_str (), "Editor") ;
    ColoursFromIni (&ini, &got, &defaults) ;
    for (int i = 0 ; i < MemberColours ; i++)
    {
      COLORREF want = RGB (i, i, i) ;
      if (strcmp (ColourMemberNames [i], "TextForeground") == 0)
        want = RGB (0x10, 0x20, 0x30) ;
      else if (strcmp (ColourMemberNames [i], "KeywordForeground") == 0)
        want = CLR_INVALID ;
      CHECK_CONTEXT ("ColoursFromIni: %s", ColourMemberNames [i]) ;
      CHECK_EQ (Hex (got.*ColourMembers [i]), Hex (want)) ;
    }
  }

  // StylesToIni: all 12 keys under the members' names, each as its word (an out-of-range value as "normal")
  {
    CodemaxFontStyles s ;
    for (int i = 0 ; i < MemberStyles ; i++)
      s.*StyleMembers [i] = (BYTE) (i % 6) ;          // 5 is out of range
    std::map<std::string, std::string> written ;
    CEditIni ini (none.c_str (), "Editor") ;
    ini.m_Capture = &written ;
    StylesToIni (&s, &ini) ;
    CHECK_CONTEXT ("StylesToIni") ;
    CHECK_EQ (written.size (), (size_t) MemberStyles) ;
    for (int i = 0 ; i < MemberStyles ; i++)
    {
      CHECK_CONTEXT ("StylesToIni: %s", StyleMemberNames [i]) ;
      CHECK_EQ (written [std::string ("Styles/") + StyleMemberNames [i]], std::string (i % 6 == 5 ? "normal" : StyleWords [i % 6])) ;
    }
  }

  // StylesFromIni: missing or unreadable -> the default passed in
  {
    std::string file = folder.File ("styles.ini") ;
    CHECK (WriteFileBytes (file, "[Styles]\r\nKeyword=bold\r\nComment=heavy\r\nString=Bold Italic\r\nLineNumber=underline\r\n")) ;
    CodemaxFontStyles defaults ;
    for (int i = 0 ; i < MemberStyles ; i++)
      defaults.*StyleMembers [i] = (BYTE) (i % 5) ;
    CodemaxFontStyles got ;
    memset (&got, 0x77, sizeof (got)) ;
    CEditIni ini (file.c_str (), "Editor") ;
    StylesFromIni (&ini, &got, &defaults) ;
    for (int i = 0 ; i < MemberStyles ; i++)
    {
      int want = i % 5 ;
      if (strcmp (StyleMemberNames [i], "Keyword") == 0)
        want = CODEMAX_FONT_BOLD ;
      else if (strcmp (StyleMemberNames [i], "String") == 0)
        want = CODEMAX_FONT_BOLDITALIC ;
      else if (strcmp (StyleMemberNames [i], "LineNumber") == 0)
        want = CODEMAX_FONT_UNDERLINE ;
      CHECK_CONTEXT ("StylesFromIni: %s", StyleMemberNames [i]) ;
      CHECK_EQ ((int) (got.*StyleMembers [i]), want) ;
    }
  }
  CHECK_CONTEXT ("temporary folder removed") ;
  CHECK (folder.Remove ()) ;
}

//------------------------------------------------------------------------------------------------------------------------
// [Display] (settings.h, pvedit.ini's header): the flags as 1 = on, 0 = off; Zoom -10 to 60 (Scintilla's limits);
// Technology 0 = GDI, 1 = DirectWrite; RegexSyntax "basic" or "ecmascript". DisplayFromIni: a missing or bad value
// gives the default (SetDefaultDisplay: only the brace highlight and the error text on).

TEST_GROUP (SettingsDisplayIni)
{
  const EditDisplay defaults = DocumentedDisplayDefaults () ;
  EditDisplay d ;
  memset (&d, 0x5a, sizeof (d)) ;
  SetDefaultDisplay (&d) ;
  CHECK_CONTEXT ("SetDefaultDisplay") ;
  CHECK_EQ (DisplayDifference (d, defaults), std::string ("")) ;

  // DisplayToIni writes every key: the 11 flags, then Zoom, Technology, RegexSyntax
  {
    EditDisplay e = defaults ;
    e.LineNumbers = true ;
    e.ShowErrorText = false ;
    e.Zoom = -3 ;
    e.Technology = 1 ;
    e.RegexSyntax = rsECMAScript ;
    std::map<std::string, std::string> written ;
    CEditIni ini ("", "Editor") ;
    ini.m_Capture = &written ;
    DisplayToIni (&e, &ini) ;
    CHECK_CONTEXT ("DisplayToIni") ;
    CHECK_EQ (written.size (), (size_t) DisplayBoolCount + 3) ;
    for (int i = 0 ; i < DisplayBoolCount ; i++)
    {
      CHECK_CONTEXT ("DisplayToIni: %s", DisplayBools [i].Name) ;
      CHECK_EQ (written [std::string ("Display/") + DisplayBools [i].Name], std::string (e.*DisplayBools [i].Field ? "1" : "0")) ;
    }
    CHECK_CONTEXT ("DisplayToIni: numbers") ;
    CHECK_EQ (written ["Display/Zoom"], std::string ("-3")) ;
    CHECK_EQ (written ["Display/Technology"], std::string ("1")) ;
    CHECK_EQ (written ["Display/RegexSyntax"], std::string ("ecmascript")) ;
    e.RegexSyntax = rsBasic ;
    DisplayToIni (&e, &ini) ;
    CHECK_EQ (written ["Display/RegexSyntax"], std::string ("basic")) ;
  }

  TempFolder folder ("display") ;
  if (!CHECK (folder.Ok ()))
    return ;

  // no file at all: the defaults
  {
    std::string file = folder.File ("absent.ini") ;
    CEditIni ini (file.c_str (), "Editor") ;
    memset (&d, 0x5a, sizeof (d)) ;
    DisplayFromIni (&ini, &d) ;
    CHECK_CONTEXT ("DisplayFromIni, no file") ;
    CHECK_EQ (DisplayDifference (d, defaults), std::string ("")) ;
    CHECK (!FileExists (file)) ;
  }

  // one key at a time: that field as expected, every other one at its default
  static const struct { const char *Key ; const char *Value ; bool EditDisplay::*Field ; bool Expected ; } flags [] =
  {
    { "LineNumbers",          "1",     &EditDisplay::LineNumbers,          true  },
    { "LineNumbers",          "0",     &EditDisplay::LineNumbers,          false },
    { "LineNumbers",          "yes",   &EditDisplay::LineNumbers,          false },   // bad: the default
    { "BraceHighlight",       "0",     &EditDisplay::BraceHighlight,       false },
    { "BraceHighlight",       "1",     &EditDisplay::BraceHighlight,       true  },
    { "BraceHighlight",       "yes",   &EditDisplay::BraceHighlight,       true  },   // bad: the default
    { "BraceHighlight",       "",      &EditDisplay::BraceHighlight,       true  },   // empty: the default
    { "ShowErrorText",        "0",     &EditDisplay::ShowErrorText,        false },
    { "ShowErrorText",        "off",   &EditDisplay::ShowErrorText,        true  },
    { "FoldMargin",           "1",     &EditDisplay::FoldMargin,           true  },
    { "HighlightCurrentLine", "1",     &EditDisplay::HighlightCurrentLine, true  },
    { "IndentGuides",         "1",     &EditDisplay::IndentGuides,         true  },
    { "WordWrap",             "1",     &EditDisplay::WordWrap,             true  },
    { "WordWrap",             "on",    &EditDisplay::WordWrap,             false },
    { "HighlightOccurrences", "1",     &EditDisplay::HighlightOccurrences, true  },
    { "ChangeHistory",        "1",     &EditDisplay::ChangeHistory,        true  },
    { "ShowLineEnds",         "1",     &EditDisplay::ShowLineEnds,         true  },
    { "CompleteIdentifiers",  "1",     &EditDisplay::CompleteIdentifiers,  true  },
  } ;
  static const struct { const char *Key ; const char *Value ; int EditDisplay::*Field ; int Expected ; } numbers [] =
  {
    { "Zoom",        "-10",         &EditDisplay::Zoom,        -10 },
    { "Zoom",        "60",          &EditDisplay::Zoom,         60 },
    { "Zoom",        "7",           &EditDisplay::Zoom,          7 },
    { "Zoom",        "-1",          &EditDisplay::Zoom,         -1 },
    { "Zoom",        "-11",         &EditDisplay::Zoom,          0 },     // out of range: the default
    { "Zoom",        "61",          &EditDisplay::Zoom,          0 },
    { "Zoom",        "1000",        &EditDisplay::Zoom,          0 },
    { "Zoom",        "abc",         &EditDisplay::Zoom,          0 },
    { "Zoom",        "",            &EditDisplay::Zoom,          0 },
    { "Technology",  "1",           &EditDisplay::Technology,    1 },
    { "Technology",  "0",           &EditDisplay::Technology,    0 },
    { "Technology",  "2",           &EditDisplay::Technology,    0 },     // neither GDI nor DirectWrite: the default
    { "Technology",  "-1",          &EditDisplay::Technology,    0 },
    { "Technology",  "x",           &EditDisplay::Technology,    0 },
    { "RegexSyntax", "ecmascript",  &EditDisplay::RegexSyntax,   rsECMAScript },
    { "RegexSyntax", "ECMAScript",  &EditDisplay::RegexSyntax,   rsECMAScript },
    { "RegexSyntax", "basic",       &EditDisplay::RegexSyntax,   rsBasic },
    { "RegexSyntax", "Basic",       &EditDisplay::RegexSyntax,   rsBasic },
    { "RegexSyntax", "perl",        &EditDisplay::RegexSyntax,   rsBasic },
    { "RegexSyntax", "",            &EditDisplay::RegexSyntax,   rsBasic },
  } ;
  int n = 0 ;
  for (size_t i = 0 ; i < sizeof (flags) / sizeof (flags [0]) ; i++, n++)
  {
    char name [32] ;
    sprintf (name, "flag-%02d.ini", n) ;
    std::string file = folder.File (name) ;
    WriteFileBytes (file, std::string ("[Display]\r\n") + flags [i].Key + "=" + flags [i].Value + "\r\n") ;
    CEditIni ini (file.c_str (), "Editor") ;
    memset (&d, 0x5a, sizeof (d)) ;
    DisplayFromIni (&ini, &d) ;
    EditDisplay want = defaults ;
    want.*flags [i].Field = flags [i].Expected ;
    CHECK_CONTEXT ("DisplayFromIni, %s=%s", flags [i].Key, flags [i].Value) ;
    CHECK_EQ (DisplayDifference (d, want), std::string ("")) ;
  }
  for (size_t i = 0 ; i < sizeof (numbers) / sizeof (numbers [0]) ; i++, n++)
  {
    char name [32] ;
    sprintf (name, "number-%02d.ini", n) ;
    std::string file = folder.File (name) ;
    WriteFileBytes (file, std::string ("[Display]\r\n") + numbers [i].Key + "=" + numbers [i].Value + "\r\n") ;
    CEditIni ini (file.c_str (), "Editor") ;
    memset (&d, 0x5a, sizeof (d)) ;
    DisplayFromIni (&ini, &d) ;
    EditDisplay want = defaults ;
    want.*numbers [i].Field = numbers [i].Expected ;
    CHECK_CONTEXT ("DisplayFromIni, %s=%s", numbers [i].Key, numbers [i].Value) ;
    CHECK_EQ (DisplayDifference (d, want), std::string ("")) ;
  }

  // round trips through a file: each flag turned from its default, the limits of the numbers, everything at once
  std::vector<EditDisplay> trips ;
  for (int i = 0 ; i < DisplayBoolCount ; i++)
  {
    EditDisplay e = defaults ;
    e.*DisplayBools [i].Field = !(e.*DisplayBools [i].Field) ;
    trips.push_back (e) ;
  }
  {
    EditDisplay e = defaults ;
    e.Zoom = -10 ;
    trips.push_back (e) ;
    e.Zoom = 60 ;
    trips.push_back (e) ;
    e = defaults ;
    e.Technology = 1 ;
    trips.push_back (e) ;
    e = defaults ;
    e.RegexSyntax = rsECMAScript ;
    trips.push_back (e) ;
    for (int i = 0 ; i < DisplayBoolCount ; i++)
      e.*DisplayBools [i].Field = !(defaults.*DisplayBools [i].Field) ;
    e.Zoom = 12 ;
    e.Technology = 1 ;
    trips.push_back (e) ;
  }
  for (size_t i = 0 ; i < trips.size () ; i++)
  {
    char name [32] ;
    sprintf (name, "trip-%02d.ini", (int) i) ;
    std::string file = folder.File (name) ;
    CEditIni out (file.c_str (), "Editor") ;
    DisplayToIni (&trips [i], &out) ;
    CEditIni in (file.c_str (), "Editor") ;
    memset (&d, 0x5a, sizeof (d)) ;
    DisplayFromIni (&in, &d) ;
    CHECK_CONTEXT ("display round trip %d", (int) i) ;
    CHECK_EQ (DisplayDifference (d, trips [i]), std::string ("")) ;
    // the same values again: every value is unchanged, so nothing is written
    CEditIni again (file.c_str (), "Editor") ;
    DisplayToIni (&trips [i], &again) ;
    CHECK_CONTEXT ("display written again unchanged %d", (int) i) ;
    CHECK_EQ (again.m_Writes, 0) ;
  }
  CHECK_CONTEXT ("temporary folder removed") ;
  CHECK (folder.Remove ()) ;
}

//------------------------------------------------------------------------------------------------------------------------
// GetSettings with no pvedit.ini: every value is its default (settings.h: SetDefaultSettings gives "the values
// GetSettings uses for missing keys"; the [Editor] and [Print] globals have theirs in GetSettings), and reading makes
// no file.

TEST_GROUP (SettingsReadDefaults)
{
  SavedState saved ;
  if (!NoEditorOpen ())
    return ;
  TempFolder folder ("defaults") ;
  if (!CHECK (folder.Ok ()))
    return ;
  EditRegistryBase = NoSuchKey ().c_str () ;
  EditSettingsFolder = folder.Path ().c_str () ;
  DocumentsPath = "C:\\Docs\\" ;
  std::string ini = folder.File ("pvedit.ini") ;

  // SetDefaultSettings against settings.h's constants
  EditConfigStruct def ;
  SetDefaultSettings (&def) ;
  CHECK_CONTEXT ("SetDefaultSettings") ;
  CHECK_EQ (Str (def.FontFace), std::string (DEF_FONTFACE)) ;
  CHECK_EQ (std::string (DEF_FONTFACE), std::string ("Lucida Console")) ;
  CHECK_EQ (def.FontSizeCenti, DEF_FONTSIZECENTI) ;
  CHECK_EQ (def.FontSizeCenti, 825) ;
  CHECK_EQ (def.FontWeight, FW_NORMAL) ;
  CHECK_EQ (def.FontItalic, false) ;
  CHECK (memcmp (&def.Colours, &DefaultColours, sizeof (CodemaxColors)) == 0) ;
  CHECK (memcmp (&def.FontStyles, &DefaultFontStyles, sizeof (CodemaxFontStyles)) == 0) ;
  CHECK_EQ (DisplayDifference (def.Display, DocumentedDisplayDefaults ()), std::string ("")) ;

  // every global and field set away from its default first, so that GetSettings must set each
  EditConfigStruct got ;
  SetDefaultSettings (&got) ;
  got.AutoIndent = taiNone ;
  got.SyntaxHighlighting = !def.SyntaxHighlighting ;
  got.WhiteSpaceDisplay = !def.WhiteSpaceDisplay ;
  got.TabExpand = !def.TabExpand ;
  got.LeftMarginVisible = !def.LeftMarginVisible ;
  got.CaseSensitive = !def.CaseSensitive ;
  got.WholeWordEnabled = !def.WholeWordEnabled ;
  got.DragDropEnabled = !def.DragDropEnabled ;
  got.ColumnSelEnabled = !def.ColumnSelEnabled ;
  got.RegexpEnabled = !def.RegexpEnabled ;
  got.OvertypeCaret = !def.OvertypeCaret ;
  got.SelBoundsEnabled = !def.SelBoundsEnabled ;
  got.TabKeywordExpansion = !def.TabKeywordExpansion ;
  got.ScrollBars = tssNone ;
  got.TabSize = 13 ;
  memset (&got.Colours, 0x11, sizeof (got.Colours)) ;
  memset (&got.FontStyles, 2, sizeof (got.FontStyles)) ;
  got.FontFace = "Wrong" ;
  got.FontSizeCenti = 1 ;
  got.FontWeight = 1 ;
  got.FontItalic = true ;
  got.FindMRUList = "x" ;
  got.ReplaceMRUList = "y" ;
  memset (&got.Display, 1, sizeof (got.Display)) ;
  UndoAfterSave = false ;
  ShowParseMessages = AutoLoadErrorFile = CursorBeyondEOL = false ;
  AutoReload = 7 ;
  CreateBackups = false ;
  EditDragOffset = EditStartDragOffset = 1 ;
  InitialDir = "wrong" ;
  AutoSaveDelay = 999 ;
  SetMultiLineTabs (false) ;
  PrintPointSize = PrintUseBorder = PrintTopMargin = PrintLeftMargin = PrintBottomMargin = PrintRightMargin = 5555 ;
  PrintUseColor = PrintUsePageNumbers = PrintUseFileName = false ;
  PrintUseFancyText = PrintUseDateTime = PrintMarginUnitsMetric = true ;
  RecentFiles.Clear () ;
  RecentFiles.AppendItem ("C:\\stale.pov") ;
  OlderFiles.Clear () ;
  OlderFiles.AppendItem ("C:\\stale.pov") ;

  CEditIni t (ini.c_str (), "Editor") ;
  GetSettings (&t, &got, false) ;
  CHECK_CONTEXT ("GetSettings without a file") ;
  CHECK_EQ (got.AutoIndent, def.AutoIndent) ;
  CHECK_EQ (got.AutoIndent, taiPrevLine) ;
  CHECK_EQ (got.SyntaxHighlighting, def.SyntaxHighlighting) ;
  CHECK_EQ (got.WhiteSpaceDisplay, def.WhiteSpaceDisplay) ;
  CHECK_EQ (got.TabExpand, def.TabExpand) ;
  CHECK_EQ (got.LeftMarginVisible, def.LeftMarginVisible) ;
  CHECK_EQ (got.CaseSensitive, def.CaseSensitive) ;
  CHECK_EQ (got.WholeWordEnabled, def.WholeWordEnabled) ;
  CHECK_EQ (got.DragDropEnabled, def.DragDropEnabled) ;
  CHECK_EQ (got.ColumnSelEnabled, def.ColumnSelEnabled) ;
  CHECK_EQ (got.RegexpEnabled, def.RegexpEnabled) ;
  CHECK_EQ (got.OvertypeCaret, def.OvertypeCaret) ;
  CHECK_EQ (got.SelBoundsEnabled, def.SelBoundsEnabled) ;
  CHECK_EQ (got.TabKeywordExpansion, def.TabKeywordExpansion) ;
  CHECK_EQ (got.ScrollBars, def.ScrollBars) ;
  CHECK_EQ (got.TabSize, def.TabSize) ;
  CHECK (memcmp (&got.Colours, &DefaultColours, sizeof (CodemaxColors)) == 0) ;
  CHECK (memcmp (&got.FontStyles, &DefaultFontStyles, sizeof (CodemaxFontStyles)) == 0) ;
  CHECK_EQ (Str (got.FontFace), std::string ("Lucida Console")) ;
  CHECK_EQ (got.FontSizeCenti, 825) ;
  CHECK_EQ (got.FontWeight, FW_NORMAL) ;
  CHECK_EQ (got.FontItalic, false) ;
  CHECK_EQ (Str (got.FindMRUList), std::string ("")) ;
  CHECK_EQ (Str (got.ReplaceMRUList), std::string ("")) ;
  CHECK_EQ (DisplayDifference (got.Display, DocumentedDisplayDefaults ()), std::string ("")) ;
  CHECK_CONTEXT ("GetSettings without a file: [Editor] globals") ;
  CHECK_EQ (UndoAfterSave, true) ;
  CHECK_EQ (AutoReload, 1) ;
  CHECK_EQ (CreateBackups, true) ;
  CHECK_EQ (EditDragOffset, 96) ;                   // 96 pixels at 100%, and no editor DPI other than 96 here
  CHECK_EQ (EditStartDragOffset, 96) ;
  CHECK_EQ (Str (InitialDir), std::string ("C:\\Docs\\Scenes")) ;
  CHECK_EQ (AutoSaveDelay, 0) ;
  CHECK_EQ (GetMultiLineTabs (), true) ;
  CHECK_EQ (ShowParseMessages, true) ;
  CHECK_EQ (AutoLoadErrorFile, true) ;
  CHECK_EQ (CursorBeyondEOL, true) ;
  CHECK_CONTEXT ("GetSettings without a file: [Print] globals") ;
  CHECK_EQ (PrintPointSize, 9) ;
  CHECK_EQ (PrintUseBorder, 0) ;
  CHECK_EQ (PrintLeftMargin, -1) ;
  CHECK_EQ (PrintTopMargin, -1) ;
  CHECK_EQ (PrintRightMargin, -1) ;
  CHECK_EQ (PrintBottomMargin, -1) ;
  CHECK_EQ (PrintUseColor, true) ;
  CHECK_EQ (PrintUseFancyText, false) ;
  CHECK_EQ (PrintUsePageNumbers, true) ;
  CHECK_EQ (PrintUseDateTime, false) ;
  CHECK_EQ (PrintUseFileName, true) ;
  CHECK_EQ (PrintMarginUnitsMetric, false) ;
  CHECK_CONTEXT ("GetSettings without a file: file lists and the file") ;
  CHECK_EQ (RecentFiles.ItemCount (), 0) ;
  CHECK_EQ (OlderFiles.ItemCount (), 0) ;
  CHECK_EQ (t.m_Writes, 0) ;
  CHECK (!FileExists (ini)) ;
  CHECK_CONTEXT ("temporary folder removed") ;
  CHECK (folder.Remove ()) ;
}

//------------------------------------------------------------------------------------------------------------------------
// A pvedit.ini round trip: settings changed from their defaults, written by PutSettings, read back by GetSettings into
// a clean state, equal. All 31 colours get colours of their own. The file lists keep at most 9 recent files and
// MAX_OLDER_FILES (32) older ones. The find history goes through EscapeIniText.

namespace
{

void SetChangedConfig (EditConfigStruct *ec)
{
  SetDefaultSettings (ec) ;
  ec->AutoIndent = taiScope ;
  ec->SyntaxHighlighting = false ;
  ec->WhiteSpaceDisplay = true ;
  ec->TabExpand = false ;
  ec->LeftMarginVisible = false ;
  ec->CaseSensitive = true ;
  ec->WholeWordEnabled = true ;
  ec->DragDropEnabled = false ;
  ec->ColumnSelEnabled = false ;
  ec->RegexpEnabled = true ;
  ec->OvertypeCaret = false ;
  ec->SelBoundsEnabled = true ;
  ec->TabKeywordExpansion = false ;
  ec->ScrollBars = tssVertical ;
  ec->TabSize = 6 ;
  for (int i = 0 ; i < MemberColours ; i++)
    ec->Colours.*ColourMembers [i] = RGB (i * 7 + 1, 200 - i * 3, i * 5 + 9) ;
  for (int i = 0 ; i < MemberStyles ; i++)
    ec->FontStyles.*StyleMembers [i] = (BYTE) ((i + 1) % 5) ;
  ec->FontFace = "Consolas" ;
  ec->FontSizeCenti = 1050 ;
  ec->FontWeight = 700 ;
  ec->FontItalic = true ;
  for (int i = 0 ; i < DisplayBoolCount ; i++)
    ec->Display.*DisplayBools [i].Field = !(ec->Display.*DisplayBools [i].Field) ;
  ec->Display.Zoom = -7 ;
  ec->Display.Technology = 1 ;
  ec->Display.RegexSyntax = rsECMAScript ;
}

const char FindList [] = "sphere\n box\n\"str\"\nback\\slash " ;
const char FindListEscaped [] = "sphere\\n box\\n\"str\"\\nback\\\\slash\\x20" ;
const char ReplaceList [] = " lead\n'q'" ;
const char ReplaceListEscaped [] = "\\x20lead\\n'q\\x27" ;

void SetChangedGlobals (void)
{
  CCodeMax::SetFindReplaceMRUList (FindList, true) ;
  CCodeMax::SetFindReplaceMRUList (ReplaceList, false) ;
  AutoSaveDelay = 5 * 60 ;
  AutoReload = 2 ;
  CreateBackups = false ;
  UndoAfterSave = false ;
  ShowParseMessages = AutoLoadErrorFile = CursorBeyondEOL = false ;
  InitialDir = "C:\\Some Dir\\scenes" ;
  EditDragOffset = 123 ;
  SetMultiLineTabs (false) ;
  PrintPointSize = 11 ;
  PrintUseBorder = 1 ;
  PrintLeftMargin = 500 ;
  PrintTopMargin = 600 ;
  PrintRightMargin = 700 ;
  PrintBottomMargin = 800 ;
  PrintUseColor = false ;
  PrintUseFancyText = true ;
  PrintUsePageNumbers = false ;
  PrintUseDateTime = true ;
  PrintUseFileName = false ;
  PrintMarginUnitsMetric = true ;
  EditNoRestore = false ;
  RecentFiles.Clear () ;
  for (int i = 0 ; i < 10 ; i++)
  {
    char item [64] ;
    sprintf (item, "C:\\r\\file%d.pov,%d,1,0,6,4,2", i, i + 1) ;
    RecentFiles.AppendItem (item) ;
  }
  OlderFiles.Clear () ;
  for (int i = 0 ; i < MAX_OLDER_FILES + 1 ; i++)
  {
    char item [64] ;
    sprintf (item, "C:\\o\\old%d.pov,1,1,0,6,4,2", i) ;
    OlderFiles.AppendItem (item) ;
  }
}

} // namespace

TEST_GROUP (SettingsFileRoundTrip)
{
  SavedState saved ;
  if (!NoEditorOpen ())
    return ;
  TempFolder folder ("roundtrip") ;
  if (!CHECK (folder.Ok ()))
    return ;
  EditRegistryBase = NoSuchKey ().c_str () ;
  EditSettingsFolder = folder.Path ().c_str () ;
  std::string ini = folder.File ("pvedit.ini") ;

  EditConfigStruct put ;
  SetChangedConfig (&put) ;
  SetChangedGlobals () ;
  {
    CEditIni t (ini.c_str (), "Editor") ;
    PutSettings (&t, &put) ;
    CHECK_CONTEXT ("PutSettings") ;
    CHECK (t.m_Writes > 0) ;
    CHECK_EQ (t.m_Failures, 0) ;
  }

  // the file as written
  CHECK_CONTEXT ("the file as written") ;
  CHECK_EQ (ReadFileBytes (ini).compare (0, sizeof (HeaderStart) - 1, HeaderStart), 0) ;
  CHECK_EQ (SectionSize (ini, "Colours"), (size_t) MemberColours) ;
  CHECK_EQ (SectionSize (ini, "Styles"), (size_t) MemberStyles) ;
  CHECK_EQ (SectionText (ini, "Font"), std::string ("Face=Consolas | Size=10.5 | Weight=700 | Italic=1")) ;
  CHECK_EQ (SectionText (ini, "Display"), std::string ("BraceHighlight=0 | ShowErrorText=0 | LineNumbers=1 | FoldMargin=1 | "
            "HighlightCurrentLine=1 | IndentGuides=1 | WordWrap=1 | HighlightOccurrences=1 | ChangeHistory=1 | ShowLineEnds=1 | "
            "CompleteIdentifiers=1 | Zoom=-7 | Technology=1 | RegexSyntax=ecmascript")) ;
  CHECK_EQ (SectionText (ini, "Open Files"), std::string ("CurrentTab=0")) ;  // no editor open
  CHECK_EQ (SectionSize (ini, "Recent Files"), (size_t) 9) ;
  CHECK_EQ (RawValue (ini, "Recent Files", "File8"), std::string ("C:\\r\\file8.pov,9,1,0,6,4,2")) ;
  CHECK_EQ (RawValue (ini, "Recent Files", "File9"), std::string ("(absent)")) ;
  CHECK_EQ (SectionSize (ini, "Older Files"), (size_t) MAX_OLDER_FILES) ;
  CHECK_EQ (RawValue (ini, "Editor", "Version"), std::string ("1")) ;
  CHECK_EQ (RawValue (ini, "Editor", "FindHistory"), std::string (FindListEscaped)) ;
  CHECK_EQ (RawValue (ini, "Editor", "ReplaceHistory"), std::string (ReplaceListEscaped)) ;
  CHECK_EQ (RawValue (ini, "Editor", "SmallMessageWindowSize"), std::string ("123")) ;
  CHECK_EQ (RawValue (ini, "Editor", "AutoSaveTime"), std::string ("5")) ;
  CHECK_EQ (RawValue (ini, "Editor", "MultiLineTabs"), std::string ("0")) ;
  CHECK_EQ (RawValue (ini, "Styles", "LineNumber"), std::string (StyleWords [(MemberStyles) % 5])) ;

  // read back into a clean state
  AutoSaveDelay = 0 ;
  AutoReload = 1 ;
  CreateBackups = true ;
  UndoAfterSave = true ;
  ShowParseMessages = AutoLoadErrorFile = CursorBeyondEOL = true ;
  InitialDir = "" ;
  EditDragOffset = EditStartDragOffset = 0 ;
  SetMultiLineTabs (true) ;
  PrintPointSize = PrintUseBorder = PrintLeftMargin = PrintTopMargin = PrintRightMargin = PrintBottomMargin = 0 ;
  PrintUseColor = PrintUseFancyText = PrintUsePageNumbers = PrintUseDateTime = PrintUseFileName = PrintMarginUnitsMetric = false ;
  RecentFiles.Clear () ;
  OlderFiles.Clear () ;
  EditConfigStruct got ;
  SetDefaultSettings (&got) ;
  CEditIni r (ini.c_str (), "Editor") ;
  GetSettings (&r, &got, false) ;
  CHECK_CONTEXT ("round trip: [Editor]") ;
  CHECK_EQ (r.m_Writes, 0) ;
  CHECK_EQ (got.AutoIndent, taiScope) ;
  CHECK_EQ (got.SyntaxHighlighting, false) ;
  CHECK_EQ (got.WhiteSpaceDisplay, true) ;
  CHECK_EQ (got.TabExpand, false) ;
  CHECK_EQ (got.LeftMarginVisible, false) ;
  CHECK_EQ (got.CaseSensitive, true) ;
  CHECK_EQ (got.WholeWordEnabled, true) ;
  CHECK_EQ (got.DragDropEnabled, false) ;
  CHECK_EQ (got.ColumnSelEnabled, false) ;
  CHECK_EQ (got.RegexpEnabled, true) ;
  CHECK_EQ (got.OvertypeCaret, false) ;
  CHECK_EQ (got.SelBoundsEnabled, true) ;
  CHECK_EQ (got.TabKeywordExpansion, false) ;
  CHECK_EQ (got.ScrollBars, tssVertical) ;
  CHECK_EQ (got.TabSize, 6) ;
  CHECK_EQ (Str (got.FindMRUList), std::string (FindList)) ;
  CHECK_EQ (Str (got.ReplaceMRUList), std::string (ReplaceList)) ;
  CHECK_EQ (AutoSaveDelay, 5 * 60) ;
  CHECK_EQ (AutoReload, 2) ;
  CHECK_EQ (CreateBackups, false) ;
  CHECK_EQ (UndoAfterSave, false) ;
  CHECK_EQ (ShowParseMessages, false) ;
  CHECK_EQ (AutoLoadErrorFile, false) ;
  CHECK_EQ (CursorBeyondEOL, false) ;
  CHECK_EQ (Str (InitialDir), std::string ("C:\\Some Dir\\scenes")) ;
  CHECK_EQ (EditDragOffset, 123) ;
  CHECK_EQ (EditStartDragOffset, 123) ;
  CHECK_EQ (GetMultiLineTabs (), false) ;
  CHECK_CONTEXT ("round trip: [Font]") ;
  CHECK_EQ (Str (got.FontFace), std::string ("Consolas")) ;
  CHECK_EQ (got.FontSizeCenti, 1050) ;
  CHECK_EQ (got.FontWeight, 700) ;
  CHECK_EQ (got.FontItalic, true) ;
  for (int i = 0 ; i < MemberColours ; i++)
  {
    CHECK_CONTEXT ("round trip: [Colours] %s", ColourMemberNames [i]) ;
    CHECK_EQ (Hex (got.Colours.*ColourMembers [i]), Hex (put.Colours.*ColourMembers [i])) ;
  }
  for (int i = 0 ; i < MemberStyles ; i++)
  {
    CHECK_CONTEXT ("round trip: [Styles] %s", StyleMemberNames [i]) ;
    CHECK_EQ ((int) (got.FontStyles.*StyleMembers [i]), (int) (put.FontStyles.*StyleMembers [i])) ;
  }
  CHECK_CONTEXT ("round trip: [Display]") ;
  CHECK_EQ (DisplayDifference (got.Display, put.Display), std::string ("")) ;
  CHECK_CONTEXT ("round trip: [Print]") ;
  CHECK_EQ (PrintPointSize, 11) ;
  CHECK_EQ (PrintUseBorder, 1) ;
  CHECK_EQ (PrintLeftMargin, 500) ;
  CHECK_EQ (PrintTopMargin, 600) ;
  CHECK_EQ (PrintRightMargin, 700) ;
  CHECK_EQ (PrintBottomMargin, 800) ;
  CHECK_EQ (PrintUseColor, false) ;
  CHECK_EQ (PrintUseFancyText, true) ;
  CHECK_EQ (PrintUsePageNumbers, false) ;
  CHECK_EQ (PrintUseDateTime, true) ;
  CHECK_EQ (PrintUseFileName, false) ;
  CHECK_EQ (PrintMarginUnitsMetric, true) ;
  CHECK_CONTEXT ("round trip: file lists") ;
  CHECK_EQ (RecentFiles.ItemCount (), 9) ;
  if (RecentFiles.ItemCount () == 9)
  {
    CHECK_EQ (Str (RecentFiles [0]), std::string ("C:\\r\\file0.pov,1,1,0,6,4,2")) ;
    CHECK_EQ (Str (RecentFiles [8]), std::string ("C:\\r\\file8.pov,9,1,0,6,4,2")) ;
  }
  CHECK_EQ (OlderFiles.ItemCount (), MAX_OLDER_FILES) ;
  if (OlderFiles.ItemCount () == MAX_OLDER_FILES)
    CHECK_EQ (Str (OlderFiles [MAX_OLDER_FILES - 1]), std::string ("C:\\o\\old31.pov,1,1,0,6,4,2")) ;
  CHECK_CONTEXT ("temporary folder removed") ;
  CHECK (folder.Remove ()) ;
}

//------------------------------------------------------------------------------------------------------------------------
// The commands that turn a setting of all files on or off. There is no menu whose tick could hold it and no editor that
// could show it: the setting is changed all the same, the file has it at once and the next start reads it. The page of
// the Preferences that has the setting shows it too.

namespace
{

// the editor's row of tabs: without it a command writes no setting, because the program has ended then
class TabWindow
{
public:
  TabWindow (void)
  {
    hTabWindow = CreateWindowEx (0, WC_TABCONTROL, "", 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, GetModuleHandle (NULL), NULL) ;
    CHECK (hTabWindow != NULL) ;
  }

  ~TabWindow (void)
  {
    DestroyWindow (hTabWindow) ;
    hTabWindow = NULL ;
  }
} ;

} // namespace

TEST_GROUP (SettingsSwitchedByCommand)
{
  static const struct { WORD Id ; const char *Section ; const char *Key ; } Switches [] =
  {
    { CM_SHOWPARSEMESSAGES,       "Editor",  "ShowParseMessages" },
    { CM_AUTOLOADERRORFILE,       "Editor",  "AutoLoadErrorFile" },
    { CM_CURSORBEYONDEOL,         "Editor",  "CursorBeyondEOL" },
    { CM_CREATEBACKUPS,           "Editor",  "CreateBackups" },
    { CM_UNDOAFTERSAVE,           "Editor",  "UndoAfterSave" },
    { CM_CONSTRAINCARET,          "Editor",  "SelBoundsEnabled" },
    { CM_OVERLAYKEYWORDEXPANSION, "Editor",  "TabKeywordExpansion" },
    { CM_SHOWWHITESPACE,          "Editor",  "WhiteSpaceDisplay" },
    { CM_WORDWRAP,                "Display", "WordWrap" },
  } ;
  SavedState saved ;
  TabWindow  tabs ;
  if (!NoEditorOpen ())
    return ;
  TempFolder folder ("switches") ;
  if (!CHECK (folder.Ok ()))
    return ;
  EditRegistryBase = NoSuchKey ().c_str () ;
  EditSettingsFolder = EditIniDir = folder.Path ().c_str () ;
  std::string ini = folder.File ("pvedit.ini") ;
  {
    CEditIni t (ini.c_str (), "Editor") ;
    GetSettings (&t, &EditConfig, false) ;            // no file: the defaults
    PutOptionSettings (&t, &EditConfig) ;
  }
  for (size_t i = 0 ; i < sizeof (Switches) / sizeof (Switches [0]) ; i++)
  {
    CHECK_CONTEXT ("%s", Switches [i].Key) ;
    int option = 0 ;
    while (option < OptionDefCount && strcmp (OptionDefs [option].Key, Switches [i].Key) != 0)
      option++ ;
    if (!CHECK (option < OptionDefCount))
      continue ;
    std::string first = RawValue (ini, Switches [i].Section, Switches [i].Key) ;
    CHECK_EQ (first, std::string (OptionValue (option) ? "1" : "0")) ;
    CHECK_EQ (OptionValue (option), OptionDefault (option)) ;

    CHECK (HandleCommand (Switches [i].Id, 0)) ;
    CHECK_EQ (OptionValue (option), OptionDefault (option) ? 0 : 1) ;
    CHECK_EQ (RawValue (ini, Switches [i].Section, Switches [i].Key), std::string (first == "1" ? "0" : "1")) ;

    // the next start
    CEditIni t (ini.c_str (), "Editor") ;
    ShowParseMessages = AutoLoadErrorFile = CursorBeyondEOL = CreateBackups = UndoAfterSave = first == "1" ;
    SetDefaultSettings (&EditConfig) ;
    GetSettings (&t, &EditConfig, false) ;
    CHECK_EQ (OptionValue (option), first == "1" ? 0 : 1) ;

    CHECK (HandleCommand (Switches [i].Id, 0)) ;
    CHECK_EQ (RawValue (ini, Switches [i].Section, Switches [i].Key), first) ;
    // Constrain Caret takes Click Beyond EOL away, and turning it off again does not bring it back
    if (Switches [i].Id == CM_CONSTRAINCARET)
      OptionApply (option - 1, 1) ;

    // the same from the Preferences
    CHECK (OptionApply (option, first == "1" ? 0 : 1)) ;
    CHECK_EQ (OptionValue (option), first == "1" ? 0 : 1) ;
    CHECK_EQ (RawValue (ini, Switches [i].Section, Switches [i].Key), std::string (first == "1" ? "0" : "1")) ;
    CHECK (OptionApply (option, first == "1" ? 1 : 0)) ;
    CHECK_EQ (RawValue (ini, Switches [i].Section, Switches [i].Key), first) ;
    if (Switches [i].Id == CM_CONSTRAINCARET)
      OptionApply (option - 1, 1) ;
  }

  // the caret is kept in the text, or it may stand behind a line's end: never both, whatever a file says
  CHECK_CONTEXT ("CursorBeyondEOL and SelBoundsEnabled") ;
  CHECK (CursorBeyondEOL && !EditConfig.SelBoundsEnabled) ;
  HandleCommand (CM_CONSTRAINCARET, 0) ;
  CHECK (!CursorBeyondEOL && EditConfig.SelBoundsEnabled) ;
  CHECK_EQ (RawValue (ini, "Editor", "CursorBeyondEOL"), std::string ("0")) ;
  HandleCommand (CM_CURSORBEYONDEOL, 0) ;
  CHECK (!CursorBeyondEOL) ;
  {
    CEditIni t (ini.c_str (), "Editor") ;
    t.WriteBool ("CursorBeyondEOL", true) ;
    t.WriteBool ("SelBoundsEnabled", true) ;
    GetSettings (&t, &EditConfig, false) ;
  }
  CHECK (!CursorBeyondEOL && EditConfig.SelBoundsEnabled) ;
  HandleCommand (CM_CONSTRAINCARET, 0) ;
  HandleCommand (CM_CURSORBEYONDEOL, 0) ;
  CHECK (CursorBeyondEOL && !EditConfig.SelBoundsEnabled) ;
  CHECK_CONTEXT ("temporary folder removed") ;
  CHECK (folder.Remove ()) ;
}

//------------------------------------------------------------------------------------------------------------------------
// The Preferences (pvprefsdata.h): whatever the editor writes to pvedit.ini has a control there, or is no setting.

TEST_GROUP (SettingsAllInPreferences)
{
  SavedState saved ;
  TabWindow  tabs ;
  if (!NoEditorOpen ())
    return ;
  TempFolder folder ("preferences") ;
  if (!CHECK (folder.Ok ()))
    return ;
  EditRegistryBase = NoSuchKey ().c_str () ;
  EditSettingsFolder = EditIniDir = folder.Path ().c_str () ;
  std::string ini = folder.File ("pvedit.ini") ;
  {
    CEditIni t (ini.c_str (), "Editor") ;
    GetSettings (&t, &EditConfig, false) ;
    PutSettings (&t, &EditConfig) ;
    PutOptionSettings (&t, &EditConfig) ;
  }

  char sections [1024] ;
  int keys = 0 ;
  CHECK (GetPrivateProfileSectionNames (sections, sizeof (sections), ini.c_str ()) < sizeof (sections) - 2) ;
  for (const char *section = sections ; *section != '\0' ; section += strlen (section) + 1)
  {
    char names [8192] ;
    CHECK (GetPrivateProfileString (section, NULL, "", names, sizeof (names), ini.c_str ()) < sizeof (names) - 2) ;
    for (const char *name = names ; *name != '\0' ; name += strlen (name) + 1)
    {
      std::string key = std::string (section) + "/" + name ;
      CHECK_CONTEXT ("%s", key.c_str ()) ;
      bool found = strcmp (section, "Open Files") == 0 ;            // (what was open the last time)
      for (int i = 0 ; OptionStateKeys [i] != NULL ; i++)
        found = found || key == OptionStateKeys [i] ;
      for (int i = 0 ; i < povwin::PrefRowCount ; i++)
        found = found || ((povwin::PrefRows [i].Family == povwin::pfEditor || povwin::PrefRows [i].Family == povwin::pfMessages) &&
                          povwin::PrefHoldsKey (povwin::PrefRows [i], key)) ;
      CHECK (found) ;
      keys++ ;
    }
  }
  CHECK_CONTEXT ("the number of keys in the file") ;
  CHECK (keys > 50) ;
  CHECK_CONTEXT ("temporary folder removed") ;
  CHECK (folder.Remove ()) ;
}

//------------------------------------------------------------------------------------------------------------------------
// Saving again (settings.h, CEditIni; pvedit.ini's header): a value is written only when it changed, so a second save
// of unchanged settings writes nothing and leaves the file's bytes and time alone, and comments, unknown keys and
// sections a user put into the file survive a save that changes something else. A /NORESTORE run (EditNoRestore)
// leaves [Open Files] as it is.

TEST_GROUP (SettingsSaveUnchanged)
{
  SavedState saved ;
  if (!NoEditorOpen ())
    return ;
  TempFolder folder ("save") ;
  if (!CHECK (folder.Ok ()))
    return ;
  EditRegistryBase = NoSuchKey ().c_str () ;
  EditSettingsFolder = folder.Path ().c_str () ;
  std::string ini = folder.File ("pvedit.ini") ;

  EditConfigStruct put ;
  SetChangedConfig (&put) ;
  SetChangedGlobals () ;
  {
    CEditIni t (ini.c_str (), "Editor") ;
    PutSettings (&t, &put) ;
    CHECK_CONTEXT ("first save") ;
    CHECK (t.m_Writes > 0) ;
  }

  // a second save of the same settings
  {
    std::string before = ReadFileBytes (ini) ;
    FILETIME    t0 = WriteTime (ini) ;
    Sleep (50) ;
    EditConfigStruct same = put ;
    CEditIni t (ini.c_str (), "Editor") ;
    PutSettings (&t, &same) ;
    CHECK_CONTEXT ("second save, nothing changed") ;
    CHECK_EQ (t.m_Writes, 0) ;
    CHECK_EQ (t.m_Failures, 0) ;
    CHECK (ReadFileBytes (ini) == before) ;
    FILETIME t1 = WriteTime (ini) ;
    CHECK_EQ (CompareFileTime (&t0, &t1), 0) ;
  }

  // a user's comments, an unknown key and an unknown section, then one real change
  {
    std::string text = ReadFileBytes (ini) ;
    size_t at = text.find ("[Editor]\r\n") ;
    if (!CHECK (at != std::string::npos))
      return ;
    text.insert (at + 10, "; a comment typed by hand\r\nMyOwnKey=keep me\r\n") ;
    at = text.find ("[Colours]\r\n") ;
    if (!CHECK (at != std::string::npos))
      return ;
    text.insert (at + 11, "; my colors\r\n") ;
    at = text.find ("[Recent Files]\r\n") ;
    if (!CHECK (at != std::string::npos))
      return ;
    text.insert (at + 16, "; recent note\r\n") ;
    text += "[My Section]\r\nMine=1\r\n" ;
    CHECK (WriteFileBytes (ini, text)) ;
    EditConfigStruct changed = put ;
    changed.TabSize = 3 ;
    CEditIni t (ini.c_str (), "Editor") ;
    PutSettings (&t, &changed) ;
    std::string after = ReadFileBytes (ini) ;
    CHECK_CONTEXT ("save after hand edits, TabSize changed") ;
    CHECK_EQ (t.m_Writes, 1) ;
    CHECK (after.find ("; a comment typed by hand\r\n") != std::string::npos) ;
    CHECK (after.find ("MyOwnKey=keep me\r\n") != std::string::npos) ;
    CHECK (after.find ("; my colors\r\n") != std::string::npos) ;
    CHECK (after.find ("; recent note\r\n") != std::string::npos) ;
    CHECK (after.find ("[My Section]\r\nMine=1\r\n") != std::string::npos) ;
    CHECK (after.find ("TabSize=3\r\n") != std::string::npos) ;
    CHECK (after.find ("TabSize=6\r\n") == std::string::npos) ;
    CHECK_EQ (after.compare (0, sizeof (HeaderStart) - 1, HeaderStart), 0) ;
    CHECK (after.find ("; [Display] 1 = on, 0 = off") != std::string::npos) ;
    // and once more unchanged: nothing
    CEditIni t2 (ini.c_str (), "Editor") ;
    PutSettings (&t2, &changed) ;
    CHECK_CONTEXT ("save after hand edits, again unchanged") ;
    CHECK_EQ (t2.m_Writes, 0) ;
    CHECK (ReadFileBytes (ini) == after) ;
    put = changed ;
  }

  // /NORESTORE: [Open Files] is left as it is; without it, replaced (with no editor open: CurrentTab=0 alone)
  {
    std::vector<std::string> open ;
    open.push_back ("CurrentTab=1") ;
    open.push_back ("File0=C:\\x\\a.pov,1,1,0,6,4,2") ;
    open.push_back ("File1=C:\\x\\b\\x2cc.pov,2,1,0,6,4,2") ;
    CEditIni o (ini.c_str (), "Open Files") ;
    o.WriteSection (open) ;
    std::string before = SectionText (ini, "Open Files") ;
    CHECK_CONTEXT ("/NORESTORE") ;
    CHECK_EQ (before, std::string ("CurrentTab=1 | File0=C:\\x\\a.pov,1,1,0,6,4,2 | File1=C:\\x\\b\\x2cc.pov,2,1,0,6,4,2")) ;
    EditNoRestore = true ;
    EditConfigStruct same = put ;
    CEditIni t (ini.c_str (), "Editor") ;
    PutSettings (&t, &same) ;
    CHECK_EQ (SectionText (ini, "Open Files"), before) ;
    CHECK_EQ (t.m_Writes, 0) ;
    EditNoRestore = false ;
    CEditIni t2 (ini.c_str (), "Editor") ;
    PutSettings (&t2, &same) ;
    CHECK_CONTEXT ("without /NORESTORE") ;
    CHECK_EQ (SectionText (ini, "Open Files"), std::string ("CurrentTab=0")) ;
    CHECK_EQ (t2.m_Writes, 1) ;
  }
  CHECK_CONTEXT ("temporary folder removed") ;
  CHECK (folder.Remove ()) ;
}

//------------------------------------------------------------------------------------------------------------------------
// GetSettings on values a user may have typed wrong. The documented fallbacks: TabSize 1 to 64, ScrollBars one of the
// four TScrollStyle values, [Font] Weight 1 to 1000, Size 1 to 400 points, an empty Face: each otherwise the default;
// a colour empty is the Windows default (CLR_INVALID), unreadable the default; a style word unknown the default;
// FindHistory is unescaped; SmallMessageWindowSize is in 96-DPI pixels.

namespace
{

struct BadRow
{
  const char *Section ;
  const char *Key ;
  const char *Value ;
  std::string (*Get) (const EditConfigStruct &ec) ;
  const char *Expected ;
} ;

std::string IntText (int v)
{
  return (std::to_string (v)) ;
}

const BadRow BadRows [] =
{
  { "Editor", "TabSize",    "0",    [] (const EditConfigStruct &e) { return (IntText (e.TabSize)) ; }, "4" },
  { "Editor", "TabSize",    "1",    [] (const EditConfigStruct &e) { return (IntText (e.TabSize)) ; }, "1" },
  { "Editor", "TabSize",    "64",   [] (const EditConfigStruct &e) { return (IntText (e.TabSize)) ; }, "64" },
  { "Editor", "TabSize",    "65",   [] (const EditConfigStruct &e) { return (IntText (e.TabSize)) ; }, "4" },
  { "Editor", "TabSize",    "-3",   [] (const EditConfigStruct &e) { return (IntText (e.TabSize)) ; }, "4" },
  { "Editor", "TabSize",    "x",    [] (const EditConfigStruct &e) { return (IntText (e.TabSize)) ; }, "4" },
  { "Editor", "ScrollBars", "0",    [] (const EditConfigStruct &e) { return (IntText (e.ScrollBars)) ; }, "0" },
  { "Editor", "ScrollBars", "2",    [] (const EditConfigStruct &e) { return (IntText (e.ScrollBars)) ; }, "2" },
  { "Editor", "ScrollBars", "3",    [] (const EditConfigStruct &e) { return (IntText (e.ScrollBars)) ; }, "3" },
  { "Editor", "ScrollBars", "4",    [] (const EditConfigStruct &e) { return (IntText (e.ScrollBars)) ; }, "3" },
  { "Editor", "ScrollBars", "-1",   [] (const EditConfigStruct &e) { return (IntText (e.ScrollBars)) ; }, "3" },
  { "Editor", "FindHistory", "\\x20a\\nb\\x20", [] (const EditConfigStruct &e) { return (Str (e.FindMRUList)) ; }, " a\nb " },
  { "Editor", "SmallMessageWindowSize", "200", [] (const EditConfigStruct &) { return (IntText (EditDragOffset)) ; }, "200" },
  { "Editor", "SmallMessageWindowSize", "abc", [] (const EditConfigStruct &) { return (IntText (EditDragOffset)) ; }, "96" },
  { "Editor", "AutoSaveTime", "2",  [] (const EditConfigStruct &) { return (IntText (AutoSaveDelay)) ; }, "120" },
  { "Font",   "Weight",     "0",    [] (const EditConfigStruct &e) { return (IntText (e.FontWeight)) ; }, "400" },
  { "Font",   "Weight",     "1",    [] (const EditConfigStruct &e) { return (IntText (e.FontWeight)) ; }, "1" },
  { "Font",   "Weight",     "1000", [] (const EditConfigStruct &e) { return (IntText (e.FontWeight)) ; }, "1000" },
  { "Font",   "Weight",     "1001", [] (const EditConfigStruct &e) { return (IntText (e.FontWeight)) ; }, "400" },
  { "Font",   "Weight",     "700",  [] (const EditConfigStruct &e) { return (IntText (e.FontWeight)) ; }, "700" },
  { "Font",   "Size",       "8.25", [] (const EditConfigStruct &e) { return (IntText (e.FontSizeCenti)) ; }, "825" },
  { "Font",   "Size",       "12",   [] (const EditConfigStruct &e) { return (IntText (e.FontSizeCenti)) ; }, "1200" },
  { "Font",   "Size",       "1",    [] (const EditConfigStruct &e) { return (IntText (e.FontSizeCenti)) ; }, "100" },
  { "Font",   "Size",       "400",  [] (const EditConfigStruct &e) { return (IntText (e.FontSizeCenti)) ; }, "40000" },
  { "Font",   "Size",       "0.5",  [] (const EditConfigStruct &e) { return (IntText (e.FontSizeCenti)) ; }, "825" },
  { "Font",   "Size",       "401",  [] (const EditConfigStruct &e) { return (IntText (e.FontSizeCenti)) ; }, "825" },
  { "Font",   "Size",       "abc",  [] (const EditConfigStruct &e) { return (IntText (e.FontSizeCenti)) ; }, "825" },
  { "Font",   "Face",       "   ",  [] (const EditConfigStruct &e) { return (Str (e.FontFace)) ; }, "Lucida Console" },
  { "Font",   "Face",       "",     [] (const EditConfigStruct &e) { return (Str (e.FontFace)) ; }, "Lucida Console" },
  { "Font",   "Face",       "Courier New", [] (const EditConfigStruct &e) { return (Str (e.FontFace)) ; }, "Courier New" },
  { "Colours", "KeywordForeground", "",        [] (const EditConfigStruct &e) { return (Hex (e.Colours.KeywordForeground)) ; }, "invalid" },
  { "Colours", "KeywordForeground", "red",     [] (const EditConfigStruct &e) { return (Hex (e.Colours.KeywordForeground)) ; }, "800080" },
  { "Colours", "KeywordForeground", "#102030", [] (const EditConfigStruct &e) { return (Hex (e.Colours.KeywordForeground)) ; }, "102030" },
  { "Styles", "Keyword",    "bold",        [] (const EditConfigStruct &e) { return (IntText (e.FontStyles.Keyword)) ; }, "1" },
  { "Styles", "Keyword",    "heavy",       [] (const EditConfigStruct &e) { return (IntText (e.FontStyles.Keyword)) ; }, "0" },
  { "Styles", "Keyword",    "BOLD ITALIC", [] (const EditConfigStruct &e) { return (IntText (e.FontStyles.Keyword)) ; }, "3" },
} ;

} // namespace

TEST_GROUP (SettingsReadBadValues)
{
  SavedState saved ;
  if (!NoEditorOpen ())
    return ;
  TempFolder folder ("badvalues") ;
  if (!CHECK (folder.Ok ()))
    return ;
  EditRegistryBase = NoSuchKey ().c_str () ;
  EditSettingsFolder = folder.Path ().c_str () ;

  for (size_t i = 0 ; i < sizeof (BadRows) / sizeof (BadRows [0]) ; i++)
  {
    char name [32] ;
    sprintf (name, "bad-%02d.ini", (int) i) ;
    std::string file = folder.File (name) ;
    WriteFileBytes (file, std::string ("[") + BadRows [i].Section + "]\r\n" + BadRows [i].Key + "=" + BadRows [i].Value + "\r\n") ;
    EditConfigStruct got ;
    SetDefaultSettings (&got) ;
    CEditIni t (file.c_str (), "Editor") ;
    GetSettings (&t, &got, false) ;
    CHECK_CONTEXT ("[%s] %s=%s", BadRows [i].Section, BadRows [i].Key, BadRows [i].Value) ;
    CHECK_EQ (BadRows [i].Get (got), std::string (BadRows [i].Expected)) ;
  }
  CHECK_CONTEXT ("temporary folder removed") ;
  CHECK (folder.Remove ()) ;
}

//------------------------------------------------------------------------------------------------------------------------
// WriteMigratedSettings (settings.cpp, "One-time migration"): the old POV-Edit key's values, as ReadLegacyEditKey
// reads them, written to a new pvedit.ini with its comment header. [Editor] gets Version=1 and the listed DWORD values
// under their own names (names compare without regard to case; values of another type or size are not taken; the
// dropped ones are not written), InitialDir, and FindMRUList / ReplaceMRUList escaped as FindHistory / ReplaceHistory
// ("<empty>" meaning none). The LOGFONT blob becomes [Font] (size from the 96-DPI height, weight 0 as 400). The colour
// blob holds the first 31 colours and must be exactly that size.
// The 12-byte styles blob becomes [Styles]. Print<Name> DWORDs go to [Print] as <Name>. Open<n>, Recent<n>, Older<n>
// become File0, File1 ... in order, empty ones skipped, at most MAX_EDITORS, 9 and MAX_OLDER_FILES; [Open Files]
// starts with CurrentTab (0 when absent).

namespace
{

// the registry blob's colour n of a made-up blob; colour 3 (BookmarkBackground) unset
COLORREF BlobColour (int n)
{
  return (n == 3 ? CLR_INVALID : RGB (n * 8, 255 - n * 8, (n * 37) & 0xff)) ;
}

} // namespace

TEST_GROUP (SettingsMigrateTypical)
{
  SavedState saved ;
  if (!NoEditorOpen ())
    return ;
  TempFolder folder ("migrate") ;
  if (!CHECK (folder.Ok ()))
    return ;
  EditRegistryBase = NoSuchKey ().c_str () ;
  EditSettingsFolder = folder.Path ().c_str () ;

  LegacyEditSettings in ;
  in.Main ["AutoIndent"] = Dword (1) ;
  in.Main ["tabsize"] = Dword (8) ;                 // names are not case-sensitive
  in.Main ["TabExpand"] = Dword (0) ;
  in.Main ["SmoothScrolling"] = Dword (1) ;         // dropped
  in.Main ["HSplitterEnabled"] = Dword (0) ;        // dropped
  in.Main ["UndoLimit"] = Dword (100) ;             // dropped
  in.Main ["SmallMessageWindowSize"] = Dword (130) ;
  in.Main ["AutoSaveTime"] = Dword (5) ;
  in.Main ["CurrentTab"] = Dword (2) ;
  in.Main ["ScrollBars"] = Sz ("2") ;               // not a DWORD: not taken
  {
    LegacyValue v = Dword (1) ;
    v.Data.resize (2) ;                             // a DWORD of the wrong size: not taken
    in.Main ["DragDropEnabled"] = v ;
  }
  in.Main ["PrintPointSize"] = Dword (11) ;
  in.Main ["PrintLeftMargin"] = Dword (0xFFFFFFFF) ;
  in.Main ["PrintUseColor"] = Dword (0) ;
  LOGFONTA lf ;
  memset (&lf, 0, sizeof (lf)) ;
  lf.lfHeight = -13 ;
  lf.lfWeight = 0 ;
  lf.lfItalic = 1 ;
  strcpy (lf.lfFaceName, "Courier New") ;
  in.Main ["Font"] = Binary (&lf, sizeof (lf)) ;
  COLORREF blob [BlobColours] ;
  for (int i = 0 ; i < BlobColours ; i++)
    blob [i] = BlobColour (i) ;
  in.Main ["Colours"] = Binary (blob, sizeof (blob)) ;
  BYTE styles [12] = { 0, 1, 2, 3, 4, 9, 0, 0, 0, 0, 0, 0 } ;  // 9: out of range
  in.Main ["FontStyles"] = Binary (styles, sizeof (styles)) ;
  in.Main ["KeyBindings"] = Binary (std::string (600, 'k').data (), 600) ;   // dropped
  in.Main ["FindMRUList"] = Sz ("sphere\n box \"q\"") ;
  in.Main ["ReplaceMRUList"] = Sz ("<empty>") ;
  in.Main ["InitialDir"] = Sz ("C:\\Scenes") ;
  in.Open ["Open0"] = Sz ("C:\\s\\a.pov,1,1,0,6,4,2") ;
  in.Open ["Open1"] = Sz ("") ;                     // empty: skipped
  in.Open ["Open3"] = Sz ("C:\\s\\b\\x2cc.pov,5,1,0,6,4,2") ;
  in.Open ["Open4"] = Sz ("C:\\s\\e.pov,1,1,0,6,4,2", REG_EXPAND_SZ) ;     // not REG_SZ: skipped
  in.Recent ["Recent0"] = Sz ("C:\\s\\r0.pov,1,1,0,6,4,2") ;
  in.Recent ["Recent8"] = Sz ("C:\\s\\r8.pov,1,1,0,6,4,2") ;
  in.Recent ["Recent9"] = Sz ("C:\\s\\r9.pov,1,1,0,6,4,2") ;               // beyond the 9: not taken
  in.Older ["Older0"] = Sz ("C:\\s\\o0.pov,1,1,0,6,4,2") ;
  in.Older ["Older31"] = Sz ("C:\\s\\o31.pov,1,1,0,6,4,2") ;
  in.Older ["Older32"] = Sz ("C:\\s\\o32.pov,1,1,0,6,4,2") ;               // beyond MAX_OLDER_FILES

  std::string file = folder.File ("pvedit.ini") ;
  WriteMigratedSettings (in, file.c_str ()) ;
  std::string text = ReadFileBytes (file) ;
  CHECK_CONTEXT ("migrated file") ;
  CHECK_EQ (text.compare (0, sizeof (HeaderStart) - 1, HeaderStart), 0) ;
  CHECK_EQ (SectionText (file, "Editor"), std::string ("Version=1 | AutoIndent=1 | TabSize=8 | TabExpand=0 | AutoSaveTime=5 | "
            "SmallMessageWindowSize=130 | InitialDir=C:\\Scenes | FindHistory=sphere\\n box \"q\\x22 | ReplaceHistory=")) ;
  CHECK_EQ (SectionText (file, "Font"), std::string ("Face=Courier New | Size=9.75 | Weight=400 | Italic=1")) ;
  CHECK_EQ (SectionText (file, "Print"), std::string ("PointSize=11 | LeftMargin=-1 | UseColor=0")) ;
  CHECK_EQ (SectionText (file, "Open Files"), std::string ("CurrentTab=2 | File0=C:\\s\\a.pov,1,1,0,6,4,2 | File1=C:\\s\\b\\x2cc.pov,5,1,0,6,4,2")) ;
  CHECK_EQ (SectionText (file, "Recent Files"), std::string ("File0=C:\\s\\r0.pov,1,1,0,6,4,2 | File1=C:\\s\\r8.pov,1,1,0,6,4,2")) ;
  CHECK_EQ (SectionText (file, "Older Files"), std::string ("File0=C:\\s\\o0.pov,1,1,0,6,4,2 | File1=C:\\s\\o31.pov,1,1,0,6,4,2")) ;
  CHECK_EQ (SectionText (file, "Display"), std::string ("")) ;
  CHECK_EQ (SectionText (file, "Styles"), std::string ("Text=normal | Number=bold | Keyword=italic | Operator=bold italic | "
            "ScopeKeyword=underline | Comment=normal | String=normal | TagText=normal | TagEntity=normal | TagElementName=normal | "
            "TagAttributeName=normal | LineNumber=normal")) ;
  CHECK_EQ (SectionSize (file, "Colours"), (size_t) BlobColours) ;
  CHECK_CONTEXT ("migrated file: values not taken") ;
  CHECK (text.find ("SmoothScrolling") == std::string::npos) ;
  CHECK (text.find ("Splitter") == std::string::npos) ;
  CHECK (text.find ("UndoLimit") == std::string::npos) ;
  CHECK (text.find ("KeyBindings") == std::string::npos) ;
  CHECK (text.find ("ScrollBars=") == std::string::npos) ;
  CHECK (text.find ("DragDropEnabled=") == std::string::npos) ;
  CHECK (text.find ("e.pov") == std::string::npos) ;
  CHECK (text.find ("r9.pov") == std::string::npos) ;
  CHECK (text.find ("o32.pov") == std::string::npos) ;
  for (int i = 0 ; i < BlobColours ; i++)
  {
    CHECK_CONTEXT ("migrated colour %s", ColourMemberNames [i]) ;
    CHECK_EQ (RawValue (file, "Colours", ColourMemberNames [i]), i == 3 ? std::string ("") : "#" + Hex (BlobColour (i))) ;
  }

  // read back with GetSettings
  EditConfigStruct got ;
  SetDefaultSettings (&got) ;
  CEditIni t (file.c_str (), "Editor") ;
  GetSettings (&t, &got, false) ;
  CHECK_CONTEXT ("migrated file read back") ;
  CHECK_EQ (got.AutoIndent, taiScope) ;
  CHECK_EQ (got.TabSize, 8) ;
  CHECK_EQ (got.TabExpand, false) ;
  CHECK_EQ (got.ScrollBars, tssBoth) ;              // not taken: the default
  CHECK_EQ (Str (got.FindMRUList), std::string ("sphere\n box \"q\"")) ;
  CHECK_EQ (Str (got.ReplaceMRUList), std::string ("")) ;
  CHECK_EQ (Str (InitialDir), std::string ("C:\\Scenes")) ;
  CHECK_EQ (EditDragOffset, 130) ;
  CHECK_EQ (AutoSaveDelay, 5 * 60) ;
  CHECK_EQ (PrintPointSize, 11) ;
  CHECK_EQ (PrintLeftMargin, -1) ;
  CHECK_EQ (PrintUseColor, false) ;
  CHECK_EQ (Str (got.FontFace), std::string ("Courier New")) ;
  CHECK_EQ (got.FontSizeCenti, 975) ;
  CHECK_EQ (got.FontWeight, 400) ;
  CHECK_EQ (got.FontItalic, true) ;
  CHECK_EQ (RecentFiles.ItemCount (), 2) ;
  CHECK_EQ (OlderFiles.ItemCount (), 2) ;
  for (int i = 0 ; i < MemberColours ; i++)
  {
    CHECK_CONTEXT ("migrated colour read back: %s", ColourMemberNames [i]) ;
    CHECK_EQ (Hex (got.Colours.*ColourMembers [i]), Hex (i < BlobColours ? BlobColour (i) : CLR_INVALID)) ;
  }
  for (int i = 0 ; i < MemberStyles ; i++)
  {
    CHECK_CONTEXT ("migrated style read back: %s", StyleMemberNames [i]) ;
    CHECK_EQ ((int) (got.FontStyles.*StyleMembers [i]), styles [i] <= CODEMAX_FONT_UNDERLINE ? (int) styles [i] : CODEMAX_FONT_NORMAL) ;
  }

  // migrating the same values again changes nothing
  WriteMigratedSettings (in, file.c_str ()) ;
  CHECK_CONTEXT ("migrated again") ;
  CHECK (ReadFileBytes (file) == text) ;
  CHECK_CONTEXT ("temporary folder removed") ;
  CHECK (folder.Remove ()) ;
}

TEST_GROUP (SettingsMigrateBoundary)
{
  SavedState saved ;
  if (!NoEditorOpen ())
    return ;
  TempFolder folder ("migrate-limits") ;
  if (!CHECK (folder.Ok ()))
    return ;
  EditRegistryBase = NoSuchKey ().c_str () ;
  EditSettingsFolder = folder.Path ().c_str () ;

  // nothing at all: the header, Version and CurrentTab=0
  {
    std::string file = folder.File ("empty.ini") ;
    LegacyEditSettings in ;
    WriteMigratedSettings (in, file.c_str ()) ;
    CHECK_CONTEXT ("empty key") ;
    CHECK_EQ (ReadFileBytes (file).compare (0, sizeof (HeaderStart) - 1, HeaderStart), 0) ;
    CHECK_EQ (SectionText (file, "Editor"), std::string ("Version=1")) ;
    CHECK_EQ (SectionText (file, "Open Files"), std::string ("CurrentTab=0")) ;
    CHECK_EQ (SectionText (file, "Recent Files"), std::string ("")) ;
    CHECK_EQ (SectionText (file, "Older Files"), std::string ("")) ;
    CHECK_EQ (SectionText (file, "Font"), std::string ("")) ;
    CHECK_EQ (SectionText (file, "Colours"), std::string ("")) ;
    CHECK_EQ (SectionText (file, "Styles"), std::string ("")) ;
    CHECK_EQ (SectionText (file, "Print"), std::string ("")) ;
  }

  // blobs of the wrong size and values of the wrong type are not taken
  {
    std::string file = folder.File ("sizes.ini") ;
    LegacyEditSettings in ;
    std::vector<char> zeros (256, 0) ;
    in.Main ["Colours"] = Binary (&zeros [0], 33 * sizeof (COLORREF)) ;   // the 33 colours of today's struct: not the blob
    in.Main ["FontStyles"] = Binary (&zeros [0], 11) ;
    in.Main ["Font"] = Binary (&zeros [0], sizeof (LOGFONTA) - 1) ;
    in.Main ["CurrentTab"] = Sz ("3") ;
    in.Main ["PrintPointSize"] = Sz ("12") ;
    in.Main ["InitialDir"] = Dword (5) ;
    WriteMigratedSettings (in, file.c_str ()) ;
    CHECK_CONTEXT ("wrong sizes and types") ;
    CHECK_EQ (SectionText (file, "Colours"), std::string ("")) ;
    CHECK_EQ (SectionText (file, "Styles"), std::string ("")) ;
    CHECK_EQ (SectionText (file, "Font"), std::string ("")) ;
    CHECK_EQ (SectionText (file, "Print"), std::string ("")) ;
    CHECK_EQ (SectionText (file, "Editor"), std::string ("Version=1")) ;
    CHECK_EQ (SectionText (file, "Open Files"), std::string ("CurrentTab=0")) ;
  }

  // a colour blob of exactly 31 colours, all unset: the 31 keys, empty
  {
    std::string file = folder.File ("unset.ini") ;
    LegacyEditSettings in ;
    COLORREF blob [BlobColours] ;
    memset (blob, 0xff, sizeof (blob)) ;
    in.Main ["Colours"] = Binary (blob, sizeof (blob)) ;
    WriteMigratedSettings (in, file.c_str ()) ;
    CHECK_CONTEXT ("colour blob all unset") ;
    CHECK_EQ (SectionSize (file, "Colours"), (size_t) BlobColours) ;
    CHECK_EQ (RawValue (file, "Colours", "WindowBackground"), std::string ("")) ;
    CHECK_EQ (RawValue (file, "Colours", "HighlightedLine"), std::string ("")) ;
  }

  // the LOGFONT's limits: a face name of all 32 characters with no terminator, height 0, weight 0, not italic
  {
    std::string file = folder.File ("font.ini") ;
    LegacyEditSettings in ;
    LOGFONTA lf ;
    memset (&lf, 0, sizeof (lf)) ;
    memset (lf.lfFaceName, 'A', LF_FACESIZE) ;
    in.Main ["Font"] = Binary (&lf, sizeof (lf)) ;
    WriteMigratedSettings (in, file.c_str ()) ;
    CHECK_CONTEXT ("LOGFONT limits") ;
    CHECK_EQ (SectionText (file, "Font"), "Face=" + std::string (LF_FACESIZE, 'A') + " | Size=0 | Weight=400 | Italic=0") ;
    EditConfigStruct got ;
    SetDefaultSettings (&got) ;
    CEditIni t (file.c_str (), "Editor") ;
    GetSettings (&t, &got, false) ;
    CHECK_EQ (Str (got.FontFace), std::string (LF_FACESIZE, 'A')) ;
    CHECK_EQ (got.FontSizeCenti, DEF_FONTSIZECENTI) ;   // 0 pt is out of range: the default when read
    // a positive (cell) height and a non-zero italic byte
    std::string file2 = folder.File ("font2.ini") ;
    lf.lfHeight = 16 ;
    lf.lfWeight = 700 ;
    lf.lfItalic = 255 ;
    strcpy (lf.lfFaceName, "Consolas") ;
    in.Main ["Font"] = Binary (&lf, sizeof (lf)) ;
    WriteMigratedSettings (in, file2.c_str ()) ;
    CHECK_EQ (SectionText (file2, "Font"), std::string ("Face=Consolas | Size=12 | Weight=700 | Italic=1")) ;
  }

  // DWORD extremes are written as they are (GetSettings checks the ranges), empty texts as empty values
  {
    std::string file = folder.File ("values.ini") ;
    LegacyEditSettings in ;
    in.Main ["TabSize"] = Dword (0xFFFFFFFF) ;
    in.Main ["PrintLeftMargin"] = Dword (0x7FFFFFFF) ;
    in.Main ["PrintTopMargin"] = Dword (0x80000000) ;
    in.Main ["CurrentTab"] = Dword (31) ;
    in.Main ["FindMRUList"] = Sz ("") ;
    in.Main ["ReplaceMRUList"] = Sz ("<empty>") ;
    in.Main ["InitialDir"] = Sz ("") ;
    WriteMigratedSettings (in, file.c_str ()) ;
    CHECK_CONTEXT ("DWORD extremes, empty texts") ;
    CHECK_EQ (SectionText (file, "Editor"), std::string ("Version=1 | TabSize=-1 | InitialDir= | FindHistory= | ReplaceHistory=")) ;
    CHECK_EQ (SectionText (file, "Print"), std::string ("LeftMargin=2147483647 | TopMargin=-2147483648")) ;
    CHECK_EQ (SectionText (file, "Open Files"), std::string ("CurrentTab=31")) ;
    EditConfigStruct got ;
    SetDefaultSettings (&got) ;
    CEditIni t (file.c_str (), "Editor") ;
    GetSettings (&t, &got, false) ;
    CHECK_EQ (got.TabSize, 4) ;
  }

  // full lists: MAX_EDITORS open files, 9 recent, MAX_OLDER_FILES older; one more of each not taken
  {
    std::string file = folder.File ("lists.ini") ;
    LegacyEditSettings in ;
    char name [32] ;
    char value [64] ;
    for (int i = 0 ; i <= MAX_EDITORS ; i++)
    {
      sprintf (name, "Open%d", i) ;
      sprintf (value, "C:\\o\\%d.pov,1,1,0,6,4,2", i) ;
      in.Open [name] = Sz (value) ;
    }
    for (int i = 0 ; i <= 9 ; i++)
    {
      sprintf (name, "Recent%d", i) ;
      sprintf (value, "C:\\r\\%d.pov,1,1,0,6,4,2", i) ;
      in.Recent [name] = Sz (value) ;
    }
    for (int i = 0 ; i <= MAX_OLDER_FILES ; i++)
    {
      sprintf (name, "Older%d", i) ;
      sprintf (value, "C:\\d\\%d.pov,1,1,0,6,4,2", i) ;
      in.Older [name] = Sz (value) ;
    }
    WriteMigratedSettings (in, file.c_str ()) ;
    CHECK_CONTEXT ("full lists") ;
    CHECK_EQ (SectionSize (file, "Open Files"), (size_t) MAX_EDITORS + 1) ;   // with CurrentTab
    sprintf (name, "File%d", MAX_EDITORS - 1) ;
    sprintf (value, "C:\\o\\%d.pov,1,1,0,6,4,2", MAX_EDITORS - 1) ;
    CHECK_EQ (RawValue (file, "Open Files", name), std::string (value)) ;
    CHECK_EQ (SectionSize (file, "Recent Files"), (size_t) 9) ;
    CHECK_EQ (RawValue (file, "Recent Files", "File8"), std::string ("C:\\r\\8.pov,1,1,0,6,4,2")) ;
    CHECK_EQ (SectionSize (file, "Older Files"), (size_t) MAX_OLDER_FILES) ;
    sprintf (name, "File%d", MAX_OLDER_FILES - 1) ;
    sprintf (value, "C:\\d\\%d.pov,1,1,0,6,4,2", MAX_OLDER_FILES - 1) ;
    CHECK_EQ (RawValue (file, "Older Files", name), std::string (value)) ;
  }
  CHECK_CONTEXT ("temporary folder removed") ;
  CHECK (folder.Remove ()) ;
}

//------------------------------------------------------------------------------------------------------------------------
// The files of SetUnwantedFiles (the lists of changes of older versions, which the host names) are left out of all
// three lists that WriteMigratedSettings takes over. The entries that stay are numbered without a gap, and CurrentTab
// follows the file that was in front; if that one is left out, the one after it is in front, or else the last one.

TEST_GROUP (SettingsMigrateUnwanted)
{
  SavedState saved ;
  if (!NoEditorOpen ())
    return ;
  TempFolder folder ("migrate-unwanted") ;
  if (!CHECK (folder.Ok ()))
    return ;
  EditRegistryBase = NoSuchKey ().c_str () ;
  EditSettingsFolder = folder.Path ().c_str () ;

  std::vector<std::string> unwanted ;
  unwanted.push_back ("C:\\Docs, mine\\v3.7\\changes.txt") ;
  unwanted.push_back ("C:\\Docs, mine\\v3.7\\revision.txt") ;
  SetUnwantedFiles (unwanted) ;

  LegacyEditSettings in ;
  in.Open ["Open0"] = Sz ("C:\\Docs\\x2c mine\\v3.7\\Changes.txt,1,1,0,0,8,2") ;
  in.Open ["Open1"] = Sz ("") ;                     // a gap
  in.Open ["Open2"] = Sz ("C:\\s\\a.pov,10,1,0,6,8,2") ;
  in.Open ["Open3"] = Sz ("C:\\Docs\\x2c mine\\v3.7\\revision.txt,1,1,0,0,8,2") ;
  in.Open ["Open4"] = Sz ("C:\\s\\changes.txt,20,1,0,0,8,2") ;             // the user's own
  in.Recent ["Recent0"] = Sz ("C:\\Docs\\x2c mine\\v3.7\\revision.txt,1,1,0,0,8,2") ;
  in.Recent ["Recent1"] = Sz ("C:\\s\\r.pov,1,1,0,6,8,2") ;
  in.Older ["Older0"] = Sz ("C:\\s\\o.pov,1,1,0,6,8,2") ;
  in.Older ["Older1"] = Sz ("C:\\Docs\\x2c mine\\v3.7\\changes.txt,1,1,0,0,8,2") ;
  in.Older ["Older2"] = Sz ("C:\\s\\p.pov,1,1,0,6,8,2") ;

  // the tab in front before (0 is the message window, a gap has no tab) and after
  static const int tabs [][2] = { { 0, 0 }, { 1, 1 }, { 2, 1 }, { 3, 2 }, { 4, 2 }, { 9, 2 } } ;
  for (int i = 0 ; i < (int) (sizeof (tabs) / sizeof (tabs [0])) ; i++)
  {
    char name [32] ;
    char want [32] ;
    sprintf (name, "tab%d.ini", tabs [i][0]) ;
    sprintf (want, "CurrentTab=%d", tabs [i][1]) ;
    std::string file = folder.File (name) ;
    in.Main ["CurrentTab"] = Dword (tabs [i][0]) ;
    WriteMigratedSettings (in, file.c_str ()) ;
    CHECK_CONTEXT ("tab %d in front", tabs [i][0]) ;
    CHECK_EQ (SectionText (file, "Open Files"), want + std::string (" | File0=C:\\s\\a.pov,10,1,0,6,8,2 | File1=C:\\s\\changes.txt,20,1,0,0,8,2")) ;
    CHECK_EQ (SectionText (file, "Recent Files"), std::string ("File0=C:\\s\\r.pov,1,1,0,6,8,2")) ;
    CHECK_EQ (SectionText (file, "Older Files"), std::string ("File0=C:\\s\\o.pov,1,1,0,6,8,2 | File1=C:\\s\\p.pov,1,1,0,6,8,2")) ;
  }

  // nothing else was open: the message window
  {
    std::string file = folder.File ("alone.ini") ;
    LegacyEditSettings alone ;
    alone.Open ["Open0"] = in.Open ["Open0"] ;
    alone.Main ["CurrentTab"] = Dword (1) ;
    WriteMigratedSettings (alone, file.c_str ()) ;
    CHECK_CONTEXT ("no other file open") ;
    CHECK_EQ (SectionText (file, "Open Files"), std::string ("CurrentTab=0")) ;
  }

  // a list with none of them in it is taken over as it is, whatever the number of the tab
  {
    std::string file = folder.File ("none.ini") ;
    LegacyEditSettings none ;
    none.Open ["Open0"] = in.Open ["Open2"] ;
    none.Main ["CurrentTab"] = Dword (7) ;
    WriteMigratedSettings (none, file.c_str ()) ;
    CHECK_CONTEXT ("none of them in the list") ;
    CHECK_EQ (SectionText (file, "Open Files"), std::string ("CurrentTab=7 | File0=C:\\s\\a.pov,10,1,0,6,8,2")) ;
  }
  SetUnwantedFiles (std::vector<std::string> ()) ;
  CHECK_CONTEXT ("temporary folder removed") ;
  CHECK (folder.Remove ()) ;
}

//------------------------------------------------------------------------------------------------------------------------
// MigrateEditorSettings with no earlier version in the registry (EditRegistryBase at a key that does not exist, or
// /INIDIR's EditNoEarlierInstallation): it returns "" and writes the defaults file (WriteDefaultSettingsFile:
// Version, the default font, and the three files a new user's first start opens, in [Open Files] and [Recent Files],
// under DocumentsPath). Each of these comes with the program.

TEST_GROUP (SettingsMigrateNoKey)
{
  SavedState saved ;
  if (!NoEditorOpen ())
    return ;
  TempFolder folder ("migrate-nokey") ;
  if (!CHECK (folder.Ok ()))
    return ;
  std::string key = NoSuchKey () ;
  CHECK_CONTEXT ("the made-up registry key does not exist") ;
  if (!CHECK (!KeyExists (key)))
    return ;
  EditRegistryBase = key.c_str () ;
  EditSettingsFolder = folder.Path ().c_str () ;
  DocumentsPath = "C:\\Docs\\" ;
  std::string source = __FILE__ ;                   // tests\windows\test_settings.cpp in the folder of the source
  for (int i = 0 ; i < 3 ; i++)
    source.erase (source.find_last_of ("\\/")) ;

  for (int quiet = 0 ; quiet < 2 ; quiet++)
  {
    EditNoEarlierInstallation = quiet != 0 ;
    std::string file = folder.File (quiet ? "inidir.ini" : "nokey.ini") ;
    CStdString from = MigrateEditorSettings (file.c_str ()) ;
    CHECK_CONTEXT ("no earlier version, EditNoEarlierInstallation %d", quiet) ;
    CHECK_EQ (Str (from), std::string ("")) ;
    CHECK_EQ (ReadFileBytes (file).compare (0, sizeof (HeaderStart) - 1, HeaderStart), 0) ;
    CHECK_EQ (SectionText (file, "Editor"), std::string ("Version=1")) ;
    CHECK_EQ (SectionText (file, "Font"), std::string ("Face=Lucida Console | Size=8.25")) ;
    CHECK_EQ (SectionText (file, "Open Files"), std::string ("CurrentTab=0 | File0=C:\\Docs\\scenes\\advanced\\biscuit.pov,1,1,0,6,8,2 | "
              "File1=C:\\Docs\\scenes\\advanced\\woodbox.pov,1,1,0,6,8,2 | File2=C:\\Docs\\scenes\\realtime\\afterglow\\afterglow.pov,1,1,0,6,8,2")) ;
    CHECK_EQ (SectionText (file, "Recent Files"), std::string ("File0=C:\\Docs\\scenes\\advanced\\biscuit.pov,1,1,0,6,8,2 | "
              "File1=C:\\Docs\\scenes\\advanced\\woodbox.pov,1,1,0,6,8,2 | File2=C:\\Docs\\scenes\\realtime\\afterglow\\afterglow.pov,1,1,0,6,8,2")) ;
    EditConfigStruct got ;
    SetDefaultSettings (&got) ;
    CEditIni t (file.c_str (), "Editor") ;
    GetSettings (&t, &got, false) ;
    CHECK_EQ (got.FontSizeCenti, 825) ;
    CHECK_EQ (RecentFiles.ItemCount (), 3) ;

    const std::string open = SectionText (file, "Open Files") ;
    for (size_t at = open.find ("=C:\\Docs\\") ; at != std::string::npos ; at = open.find ("=C:\\Docs\\", at + 1))
    {
      const std::string name = open.substr (at + 9, open.find (',', at) - at - 9) ;
      CHECK_CONTEXT ("%s comes with the program", name.c_str ()) ;
      CHECK (GetFileAttributesA ((source + "\\distribution\\" + name).c_str ()) != INVALID_FILE_ATTRIBUTES) ;
    }
  }
  CHECK_CONTEXT ("the made-up registry key still does not exist") ;
  CHECK (!KeyExists (key)) ;
  CHECK_CONTEXT ("temporary folder removed") ;
  CHECK (folder.Remove ()) ;
}

//------------------------------------------------------------------------------------------------------------------------
// The font of the old message window (MessageOldFontPending and CarryOverMessageFont, msgoptions.cpp), which comes into [Messages] of pvedit.ini once.
// Not before that file has the editor's settings: RestoreState () makes them where there is no such file. One with nothing but this font would leave the
// editor without those of an earlier version, and without the files that a first start opens.

TEST_GROUP (SettingsOldMessageFont)
{
  SavedState saved ;
  if (!NoEditorOpen ())
    return ;
  TempFolder folder ("oldfont") ;
  if (!CHECK (folder.Ok ()))
    return ;
  EditSettingsFolder = EditIniDir = folder.Path ().c_str () ;
  const std::string file = folder.File ("pvedit.ini") ;

  CHECK_CONTEXT ("the editor has no settings file yet") ;
  CHECK (!MessageOldFontPending ()) ;
  CarryOverMessageFont ("Courier New", 1000, false) ;
  CHECK (GetFileAttributesA (file.c_str ()) == INVALID_FILE_ATTRIBUTES) ;
  CarryOverMessageFont ("Lucida Console", 800, true) ;
  CHECK (GetFileAttributesA (file.c_str ()) == INVALID_FILE_ATTRIBUTES) ;

  for (int usual = 0 ; usual < 2 ; usual++)
  {
    CHECK_CONTEXT (usual ? "the font that the old window had by itself" : "a font that the user had chosen") ;
    DeleteFileA (file.c_str ()) ;
    WriteDefaultSettingsFile (file.c_str (), "C:\\Docs\\") ;
    const std::string open = SectionText (file, "Open Files") ;
    CHECK (open.find ("File0=") != std::string::npos) ;
    CHECK (MessageOldFontPending ()) ;
    CarryOverMessageFont (usual ? "Lucida Console" : "Courier New", usual ? 800 : 1000, usual != 0) ;
    CHECK (!MessageOldFontPending ()) ;
    MessageSettings got ;
    MessageSettingsRead (file.c_str (), &got) ;
    CHECK_EQ (got.FontName, std::string (usual ? "" : "Courier New")) ;
    CHECK_EQ (got.FontSizeCenti, usual ? 0 : 1000) ;
    CHECK_EQ (SectionText (file, "Open Files"), open) ;
    const std::string first = SectionText (file, "Messages") ;
    CarryOverMessageFont ("Arial", 1200, false) ;                                   // (only once)
    CHECK_EQ (SectionText (file, "Messages"), first) ;
  }
  CHECK_CONTEXT ("temporary folder removed") ;
  CHECK (folder.Remove ()) ;
}

//------------------------------------------------------------------------------------------------------------------------
// The page Messages of the Preferences (options.h, moWrap to moRemember). What is changed there counts for the page and for the pane, also while
// pvedit.ini cannot be written: the editor says then that changes are kept until the program ends.

TEST_GROUP (MessageOptions)
{
  SavedState            saved ;
  TempFolder            folder ("messages") ;
  MessageSettings       s ;
  MessagePaneStyle      look ;

  if (!CHECK (folder.Ok ()))
    return ;
  EditSettingsFolder = EditIniDir = folder.Path ().c_str () ;
  const std::string ini = folder.File ("pvedit.ini") ;
  MessageSettingsDefaults (&s) ;
  const int indent = s.Indent ;
  s.FontName = "Courier New" ;
  s.FontSizeCenti = 1400 ;
  s.Indent = indent + 1 ;
  s.ColourSet [mpkError] = true ;
  s.Colours [mpkError] = RGB (1, 2, 3) ;
  s.PartSet [mppValue] = true ;
  s.Parts [mppValue] = RGB (4, 5, 6) ;
  s.Zoom = 3 ;
  CHECK (MessageSettingsWrite (ini.c_str (), &s)) ;
  CHECK_EQ (MessageOptionValue (moIndent), indent + 1) ;

  CHECK (MessageOptionApply (moIndent, indent + 2)) ;
  GetMessageLook (&look) ;
  CHECK_EQ (look.Indent, indent + 2) ;
  CHECK_EQ (MessageOptionValue (moIndent), indent + 2) ;

  CHECK_CONTEXT ("a file that cannot be written") ;
  CHECK (SetFileAttributesA (ini.c_str (), FILE_ATTRIBUTE_READONLY)) ;
  CHECK (MessageOptionApply (moIndent, indent + 3)) ;
  CHECK (MessageOptionApply (moMaxLines, 5000)) ;
  SaveMessagePaneZoom (5) ;
  GetMessageLook (&look) ;
  CHECK_EQ (MessageOptionValue (moIndent), indent + 3) ;
  CHECK_EQ (look.Indent, indent + 3) ;
  CHECK_EQ (look.Zoom, 5) ;
  CHECK_EQ (GetMessageMaxLines (), 5000) ;
  CHECK_EQ (std::string (look.FontName), std::string ("Courier New")) ;
  MessageSettingsRead (ini.c_str (), &s) ;
  CHECK_EQ (s.Indent, indent + 2) ;
  CHECK (SetFileAttributesA (ini.c_str (), FILE_ATTRIBUTE_NORMAL)) ;
  EditResetWriteFailures () ;

  CHECK_CONTEXT ("another program has changed the file") ;
  s.Indent = indent + 4 ;
  s.Zoom = 11 ;
  CHECK (MessageSettingsWrite (ini.c_str (), &s)) ;
  GetMessageLook (&look) ;
  CHECK_EQ (look.Indent, indent + 4) ;
  CHECK_EQ (MessageOptionValue (moIndent), indent + 4) ;

  CHECK (folder.Remove ()) ;
}

// Restore Defaults leaves alone what the page does not show: the zoom of the pane and the colors of parts of a line ([Messages] Zoom,
// ColourValue ...)

TEST_GROUP (MessageRestore)
{
  SavedState            saved ;
  TempFolder            folder ("restore") ;
  MessageSettings       s ;
  MessagePaneStyle      look ;

  if (!CHECK (folder.Ok ()))
    return ;
  EditSettingsFolder = EditIniDir = folder.Path ().c_str () ;
  const std::string ini = folder.File ("pvedit.ini") ;
  MessageSettingsDefaults (&s) ;
  const int indent = s.Indent ;
  s.FontName = "Courier New" ;
  s.FontSizeCenti = 1400 ;
  s.Indent = indent + 1 ;
  s.ColourSet [mpkError] = true ;
  s.Colours [mpkError] = RGB (1, 2, 3) ;
  s.PartSet [mppValue] = true ;
  s.Parts [mppValue] = RGB (4, 5, 6) ;
  s.Zoom = 11 ;
  CHECK (MessageSettingsWrite (ini.c_str (), &s)) ;

  MessageRestoreDefaults () ;
  MessageSettingsRead (ini.c_str (), &s) ;
  CHECK_EQ (s.Indent, indent) ;
  CHECK_EQ (s.FontName, std::string ()) ;
  CHECK (!s.ColourSet [mpkError]) ;
  CHECK_EQ (s.Zoom, 11) ;
  CHECK (s.PartSet [mppValue] && s.Parts [mppValue] == RGB (4, 5, 6)) ;
  GetMessageLook (&look) ;
  CHECK_EQ (look.Zoom, 11) ;
  CHECK (folder.Remove ()) ;
}
