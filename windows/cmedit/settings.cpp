//******************************************************************************
///
/// @file windows/cmedit/settings.cpp
///
/// This file is part of the editor's code.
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

#include "cmedit.h"
#include "cscintilla.h"
#include "settings.h"
#include "menusupport.h"
#include "editorinterface.h"
#include "..\pvedit.h"
#include "..\pvdpi.h"
#include "..\pvstartupfiles.h"
#include <stdio.h>
#include <algorithm>
#include <string>
#include <vector>

CodemaxColors DefaultColours =
{
  DEF_CLRWINDOW,
  DEF_CLRLEFTMARGIN,
  DEF_CLRBOOKMARK,
  DEF_CLRBOOKMARKBK,
  DEF_CLRTEXT,
  DEF_CLRTEXTBK,
  DEF_CLRNUMBER,
  DEF_CLRNUMBERBK,
  DEF_CLRKEYWORD,
  DEF_CLRKEYWORDBK,
  DEF_CLROPERATOR,
  DEF_CLROPERATORBK,
  DEF_CLRSCOPEKEYWORD,
  DEF_CLRSCOPEKEYWORDBK,
  DEF_CLRCOMMENT,
  DEF_CLRCOMMENTBK,
  DEF_CLRSTRING,
  DEF_CLRSTRINGBK,
  DEF_CLRTAGTEXT,
  DEF_CLRTAGTEXTBK,
  DEF_CLRTAGENT,
  DEF_CLRTAGENTBK,
  DEF_CLRTAGELEMNAME,
  DEF_CLRTAGELEMNAMEBK,
  DEF_CLRTAGATTRNAME,
  DEF_CLRTAGATTRNAMEBK,
  DEF_CLRLINENUMBER,
  DEF_CLRLINENUMBERBK,
  DEF_CLRHDIVIDERLINES,
  DEF_CLRVDIVIDERLINES,
  DEF_CLRHIGHLIGHTEDLINE
} ;

CodemaxColors CJCColours =
{
  CJC_CLRWINDOW,
  CJC_CLRLEFTMARGIN,
  CJC_CLRBOOKMARK,
  CJC_CLRBOOKMARKBK,
  CJC_CLRTEXT,
  CJC_CLRTEXTBK,
  CJC_CLRNUMBER,
  CJC_CLRNUMBERBK,
  CJC_CLRKEYWORD,
  CJC_CLRKEYWORDBK,
  CJC_CLROPERATOR,
  CJC_CLROPERATORBK,
  CJC_CLRSCOPEKEYWORD,
  CJC_CLRSCOPEKEYWORDBK,
  CJC_CLRCOMMENT,
  CJC_CLRCOMMENTBK,
  CJC_CLRSTRING,
  CJC_CLRSTRINGBK,
  CJC_CLRTAGTEXT,
  CJC_CLRTAGTEXTBK,
  CJC_CLRTAGENT,
  CJC_CLRTAGENTBK,
  CJC_CLRTAGELEMNAME,
  CJC_CLRTAGELEMNAMEBK,
  CJC_CLRTAGATTRNAME,
  CJC_CLRTAGATTRNAMEBK,
  CJC_CLRLINENUMBER,
  CJC_CLRLINENUMBERBK,
  CJC_CLRHDIVIDERLINES,
  CJC_CLRVDIVIDERLINES,
  CJC_CLRHIGHLIGHTEDLINE
} ;

CodemaxFontStyles DefaultFontStyles =
{
  DEF_FSTEXT,
  DEF_FSNUMBER,
  DEF_FSKEYWORD,
  DEF_FSOPERATOR,
  DEF_FSSCOPEKEYWORD,
  DEF_FSCOMMENT,
  DEF_FSSTRING,
  DEF_FSTAGTEXT,
  DEF_FSTAGENT,
  DEF_FSTAGELEMNAME,
  DEF_FSTAGATTRNAME,
  DEF_FSLINENUMBER
} ;

//------------------------------------------------------------------------------------------------------------------------

int                     AutoReload ;
int                     PrintPointSize ;
int                     PrintUseBorder ;
int                     PrintTopMargin ;
int                     PrintLeftMargin ;
int                     PrintBottomMargin ;
int                     PrintRightMargin ;
bool                    CreateBackups ;
bool                    LastOverwrite ;
bool                    UndoAfterSave ;
bool                    ShowParseMessages ;
bool                    AutoLoadErrorFile ;
bool                    CursorBeyondEOL ;
bool                    PrintUseColor ;
bool                    PrintUseFancyText ;
bool                    PrintUsePageNumbers ;
bool                    PrintUseDateTime ;
bool                    PrintUseFileName ;
bool                    PrintMarginUnitsMetric ;
bool                    EditNoRestore ;
EditConfigStruct        EditConfig ;
CStdString              EditRegistryBase = "Software\\" REGKEY ;

static const char * const *InheritVersions ;          // the versions whose registry key POV-Edit may be read (NULL-terminated)
static std::vector<std::string> UnwantedFiles ;       // SetUnwantedFiles
bool                    EditNoEarlierInstallation ;   // no settings were taken over: the registry's editor settings are not looked at
bool                    EditMayCreate = true ;        // false in an unattended start: no settings folder or file is made
CStdString              EditSettingsFolder ;          // pvengine.ini's folder, where the editor's settings files are

extern int              EditDragOffset ;
extern int              EditStartDragOffset ;
extern int              EditorCount ;
extern int              AutoSaveDelay ;
extern HWND             hMainWindow ;
extern HWND             hTabWindow ;
extern CCodeMax         *Editors [MAX_EDITORS] ;
extern CCodeMax         *Editor ;
extern CStdString       DocumentsPath;
extern CStdString       BinariesPath ;
extern CStdString       InitialDir ;
extern CStdStringList   RecentFiles ;
extern CStdStringList   OlderFiles ;

//------------------------------------------------------------------------------------------------------------------------
// CEditIni: pvedit.ini through the profile API

static const char       Absent [] = "\x01<absent>" ;

// Written once, when the file is created. The empty sections fix the order of the sections in the file. The notes
// are all at the top: the profile API adds a new key after the last line of its section, so a note inside a section
// would end up below the keys.
static const char       IniHeader [] =
  "; POV-Ray for Windows editor settings.\r\n"
  "; Written when a setting changes, from the Preferences dialog or a menu. The file lists, the find history and the\r\n"
  "; other state are written at each render's start and at exit. Only values that changed are rewritten, so comments\r\n"
  "; and the order of lines are kept (the file lists are rewritten as a whole). Saved from POV-Ray's own editor, this\r\n"
  "; file is read again at once. If it is deleted, the next start makes a new one from the settings of an earlier\r\n"
  "; version in the registry, or from the defaults. Key bindings: pvedit-keys.ini; macros: pvedit-macros.ini.\r\n"
  ";\r\n"
  "; [Editor] SmallMessageWindowSize: height of the message pane under an editor, in pixels at 100% scaling.\r\n"
  "; [Editor] FindHistory, ReplaceHistory: \\n separates the entries; \\\\ is a backslash.\r\n"
  "; [Font] Size: in points, decimals allowed (8.25). Weight: 400 normal, 700 bold.\r\n"
  "; [Colours] #RRGGBB, or empty for the Windows default color.\r\n"
  "; [Styles] normal, bold, italic, bold italic or underline.\r\n"
  "; [Open Files], [Recent Files], [Older Files]: file,line,column,top line,language,tab size,indent style,bookmarks (12:40).\r\n"
  "; [Display] 1 = on, 0 = off; most toggles are also in the View menu. Zoom: points added to the font size\r\n"
  ";   (-10 to 60; Ctrl+= and Ctrl+-, Ctrl+0 to reset, or the keypad's plus, minus and divide). Technology: 0 = GDI,\r\n"
  ";   1 = DirectWrite.\r\n"
  ";   RegexSyntax: basic (Scintilla's own) or ecmascript (C++ <regex>), for the find dialog's regular expressions.\r\n"
  "; [Messages] the message pane (Preferences, Messages page). Font, FontSize, Colour<Kind>, Weight<Kind>, HeaderColour:\r\n"
  ";   absent means the editor's font, its color scheme and the font's own weight. Zoom: the pane's own, as\r\n"
  ";   [Display] Zoom.\r\n"
  "[Editor]\r\n"
  "[Font]\r\n"
  "[Colours]\r\n"
  "[Styles]\r\n"
  "[Print]\r\n"
  "[Display]\r\n" ;

CEditIni::CEditIni (LPCSTR File, LPCSTR Section)
{
  m_File = File ;
  m_Section = Section ;
  m_Writes = 0 ;
  m_Failures = 0 ;
  m_Only = NULL ;
  m_Capture = NULL ;
}

bool CEditIni::Wanted (LPCSTR Name)
{
  if (m_Only == NULL)
    return (true) ;
  for (size_t i = 0 ; i < m_Only->size () ; i++)
  {
    const std::string &k = (*m_Only) [i] ;
    size_t slash = k.find ('/') ;
    if (slash == std::string::npos || slash != m_Section.length () || _strnicmp (k.c_str (), m_Section, slash) != 0)
      continue ;
    if (k.compare (slash + 1, std::string::npos, "*") == 0 || _stricmp (k.c_str () + slash + 1, Name) == 0)
      return (true) ;
  }
  return (false) ;
}

//------------------------------------------------------------------------------------------------------------------------
// The daily backup of the settings files. The first time on a local date that the program is about to change one of
// them, the file as it stands is copied to backups\<name>-<yyyy>-<mm>-<dd>.<ext> in its folder ("pvengine-2026-11-30.ini":
// not a second pvengine.ini to a search). One copy per file and day: a copy already there (an earlier run that day) is
// kept. The newest [General] SettingsBackups of pvengine.ini (default 14; 0: no backups) are kept for each file, older
// ones of the same pattern deleted. The copy goes to a temporary name first and is renamed. A failure does not stop the
// change and is said once per run in the message pane, as the first backup of a run is. The host calls this for
// pvengine.ini (PutHKCU), the editor through SettingsWriteString and SettingsWriteSection, and the editor's own save of a
// settings file opened in it. Theme files are the user's own and are not backed up.

static const char * const BackedUpFiles [] =
{
  "pvengine.ini", "pvedit.ini", "pvedit-keys.ini", "pvedit-macros.ini", "pvtools.ini", "povray.ini", "quickres.ini",
  "user-keywords.txt", NULL
} ;

static std::string LowerPath (const std::string &s)
{
  std::string t (s) ;
  for (size_t i = 0 ; i < t.size () ; i++)
    t [i] = (char) tolower ((unsigned char) t [i]) ;
  return (t) ;
}

static bool IsBackupOf (const char *Name, const std::string &Stem, const std::string &Ext)
{
  // <stem>-yyyy-mm-dd<ext>
  std::string n (Name) ;
  if (n.size () != Stem.size () + 11 + Ext.size () || _strnicmp (n.c_str (), Stem.c_str (), Stem.size ()) != 0 ||
      _stricmp (n.c_str () + n.size () - Ext.size (), Ext.c_str ()) != 0)
    return (false) ;
  const char *d = n.c_str () + Stem.size () ;
  for (int i = 0 ; i < 11 ; i++)
    if ((i == 0 || i == 5 || i == 8) ? d [i] != '-' : !isdigit ((unsigned char) d [i]))
      return (false) ;
  return (true) ;
}

extern "C" void SettingsFileBackup (const char *File)
{
  static std::string  today ;
  static std::vector<std::string> done ;            // the files backed up (or found backed up) today, lower case
  static bool         toldBackup ;
  static bool         toldFailure ;
  char                full [_MAX_PATH] ;
  char                *name ;
  SYSTEMTIME          st ;
  char                date [16] ;

  if (File == NULL || GetFullPathName (File, sizeof (full), full, &name) == 0 || name == NULL)
    return ;
  std::string folder (full, name - full) ;
  // only the settings files, and only in the settings folder in use (once the editor knows it)
  bool known = false ;
  for (const char * const *f = BackedUpFiles ; *f != NULL && !known ; f++)
    known = _stricmp (name, *f) == 0 ;
  if (!known || (!EditSettingsFolder.IsEmpty () && LowerPath (folder) != LowerPath ((LPCSTR) GetFullPath (EditSettingsFolder))))
    return ;
  // once per file and day: the first change decides (a file that does not exist yet needs no copy)
  GetLocalTime (&st) ;
  sprintf (date, "%04u-%02u-%02u", st.wYear, st.wMonth, st.wDay) ;
  if (today != date)
  {
    today = date ;
    done.clear () ;
  }
  std::string key = LowerPath (full) ;
  if (std::find (done.begin (), done.end (), key) != done.end ())
    return ;
  done.push_back (key) ;
  if (GetFileAttributes (full) == INVALID_FILE_ATTRIBUTES)
    return ;
  int keep = GetPrivateProfileInt ("General", "SettingsBackups", SettingsBackupsDefault, (folder + "pvengine.ini").c_str ()) ;
  if (keep <= 0)
    return ;
  std::string base (name) ;
  size_t dot = base.rfind ('.') ;
  std::string stem = dot == std::string::npos ? base : base.substr (0, dot) ;
  std::string ext = dot == std::string::npos ? std::string () : base.substr (dot) ;
  std::string dir = folder + "backups\\" ;
  std::string copy = dir + stem + "-" + date + ext ;
  if (GetFileAttributes (copy.c_str ()) != INVALID_FILE_ATTRIBUTES)
    return ;                                        // made earlier today
  CreateDirectory (dir.c_str (), NULL) ;
  std::string temp = copy + ".tmp" ;
  if (!CopyFile (full, temp.c_str (), FALSE) || !MoveFileEx (temp.c_str (), copy.c_str (), MOVEFILE_REPLACE_EXISTING))
  {
    DeleteFile (temp.c_str ()) ;
    if (!toldFailure)
    {
      toldFailure = true ;
      EditMessageLineLater (("Settings backup: " + std::string (name) + " could not be copied to " + dir +
                             " (the change itself is saved); no further failure is reported in this run.").c_str ()) ;
    }
    return ;
  }
  if (!toldBackup)
  {
    toldBackup = true ;
    // the path on a line of its own, the rule indented under it as the detail lines of EditNotice are
    EditMessageLineLater (("Settings backup: " + copy).c_str ()) ;
    EditMessageLineLater (("  (each settings file is copied once a day, before its first change; the newest " +
                           std::to_string (keep) + " are kept).").c_str ()) ;
  }
  // the newest copies kept, the older ones of the same pattern deleted
  std::vector<std::string> copies ;
  WIN32_FIND_DATA fd ;
  HANDLE h = FindFirstFile ((dir + stem + "-*" + ext).c_str (), &fd) ;
  if (h != INVALID_HANDLE_VALUE)
  {
    do
      if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0 && IsBackupOf (fd.cFileName, stem, ext))
        copies.push_back (fd.cFileName) ;
    while (FindNextFile (h, &fd)) ;
    FindClose (h) ;
  }
  std::sort (copies.begin (), copies.end ()) ;
  for (size_t i = 0 ; i + keep < copies.size () ; i++)
    DeleteFile ((dir + copies [i]).c_str ()) ;
}

// the editor's writes to its settings files: the day's backup first
BOOL SettingsWriteString (LPCSTR Section, LPCSTR Name, LPCSTR Value, LPCSTR File)
{
  SettingsFileBackup (File) ;
  return (WritePrivateProfileString (Section, Name, Value, File)) ;
}

BOOL SettingsWriteSection (LPCSTR Section, LPCSTR Lines, LPCSTR File)
{
  SettingsFileBackup (File) ;
  return (WritePrivateProfileSection (Section, Lines, File)) ;
}

bool CEditIni::Exists (void)
{
  return (GetFileAttributes (m_File) != INVALID_FILE_ATTRIBUTES) ;
}

bool CEditIni::CreateWithHeader (void)
{
  if (Exists ())
    return (true) ;
  FILE *f = fopen (m_File, "wb") ;
  if (f == NULL)
    return (Failed ()) ;
  fwrite (IniHeader, 1, sizeof (IniHeader) - 1, f) ;
  fclose (f) ;
  m_Writes++ ;
  return (true) ;
}

// the same header for a pvedit.ini whose first write comes from outside CEditIni (the message pane's settings,
// msgsettings.cpp, which writes [Messages] at the first start before anything else writes the file)
extern "C" void SettingsFileCreateWithHeader (const char *File)
{
  CEditIni (File, "").CreateWithHeader () ;
}

std::string ProfileString (LPCSTR File, LPCSTR Section, LPCSTR Name, LPCSTR Default)
{
  std::vector<char> buffer (4096) ;

  for (;;)
  {
    DWORD n = GetPrivateProfileString (Section, Name, Default, &buffer [0], (DWORD) buffer.size (), File) ;
    // a value cut short comes back with exactly size - 1 characters: try again with more room
    if (n < buffer.size () - 1 || buffer.size () >= 16 * 1024 * 1024)
      return (std::string (&buffer [0], n)) ;
    buffer.resize (buffer.size () * 4) ;
  }
}

// a fixed 4 KB buffer would cut a long value (a long find history) short, so the buffer grows
CStdString CEditIni::ReadString (LPCSTR Name, LPCSTR defval)
{
  std::string value = ProfileString (m_File, m_Section, Name, Absent) ;

  if (value == Absent)
    return (CStdString (defval == NULL ? "" : defval)) ;
  return (CStdString (value.c_str ())) ;
}

bool CEditIni::HasValue (LPCSTR Name)
{
  char        buffer [16] ;

  GetPrivateProfileString (m_Section, Name, Absent, buffer, sizeof (buffer), m_File) ;
  return (strcmp (buffer, Absent) != 0) ;
}

int CEditIni::ReadInt (LPCSTR Name, int defval)
{
  char        *end ;
  CStdString  s = ReadString (Name, "") ;

  s.Trim () ;
  if (s.IsEmpty ())
    return (defval) ;
  long val = strtol (s, &end, 0) ;
  return (end == s.c_str () ? defval : (int) val) ;
}

bool CEditIni::ReadBool (LPCSTR Name, bool defval)
{
  return (ReadInt (Name, defval ? 1 : 0) != 0) ;
}

bool CEditIni::WriteString (LPCSTR Name, LPCSTR data)
{
  if (!Wanted (Name))
    return (true) ;                                 // not one of the keys this write is for
  if (m_Capture != NULL)
  {
    (*m_Capture) [std::string (m_Section) + "/" + Name] = data ;
    return (true) ;
  }
  if (ProfileString (m_File, m_Section, Name, Absent) == data)
    return (true) ;                                 // unchanged: the file is not touched
  if (!CreateWithHeader ())
    return (Failed ()) ;
  m_Writes++ ;
  if (SettingsWriteString (m_Section, Name, data, m_File) == 0)
    return (Failed ()) ;
  return (true) ;
}

// a write that fails (a read-only pvedit.ini, say) is reported once per run, not silently dropped
bool CEditIni::Failed (void)
{
  m_Failures++ ;
  EditReportWriteFailure (m_File) ;
  return (false) ;
}

bool CEditIni::WriteInt (LPCSTR Name, int val)
{
  char        str [32] ;

  sprintf (str, "%d", val) ;
  return (WriteString (Name, str)) ;
}

bool CEditIni::WriteBool (LPCSTR Name, bool val)
{
  return (WriteString (Name, val ? "1" : "0")) ;
}

bool CEditIni::DeleteValue (LPCSTR Name)
{
  if (!Wanted (Name))
    return (true) ;
  if (m_Capture != NULL)
  {
    (*m_Capture) [std::string (m_Section) + "/" + Name] = Absent ;
    return (true) ;
  }
  if (!HasValue (Name))
    return (true) ;
  m_Writes++ ;
  if (SettingsWriteString (m_Section, Name, NULL, m_File) == 0)
    return (Failed ()) ;
  return (true) ;
}

std::vector<std::string> CEditIni::ReadSection (void)
{
  std::vector<std::string> lines ;
  std::vector<char>        buffer (65536) ;

  for (;;)
  {
    DWORD n = GetPrivateProfileSection (m_Section, &buffer [0], (DWORD) buffer.size (), m_File) ;
    if (n < buffer.size () - 2 || buffer.size () >= 16 * 1024 * 1024)
      break ;
    buffer.resize (buffer.size () * 4) ;
  }
  for (const char *s = &buffer [0] ; *s != '\0' ; s += strlen (s) + 1)
    if (*s != ';')
      lines.push_back (s) ;
  return (lines) ;
}

bool CEditIni::WriteSection (const std::vector<std::string> &Lines)
{
  std::string block ;

  if (m_Capture != NULL || !Wanted ("*"))
    return (true) ;                                 // a whole section only when the write is for all of it
  if (Exists () && ReadSection () == Lines)
    return (true) ;                                 // unchanged
  if (!CreateWithHeader ())
    return (Failed ()) ;
  for (size_t i = 0 ; i < Lines.size () ; i++)
    block += Lines [i] + '\0' ;
  block += '\0' ;
  if (Lines.empty ())
    block += '\0' ;
  m_Writes++ ;
  if (SettingsWriteSection (m_Section, block.data (), m_File) == 0)
    return (Failed ()) ;
  return (true) ;
}

//------------------------------------------------------------------------------------------------------------------------
// pure converters

static const char * const ColourNames [] =
{
  "WindowBackground", "LeftMarginBackground", "BookmarkForeground", "BookmarkBackground",
  "TextForeground", "TextBackground", "NumberForeground", "NumberBackground",
  "KeywordForeground", "KeywordBackground", "OperatorForeground", "OperatorBackground",
  "ScopeKeywordForeground", "ScopeKeywordBackground", "CommentForeground", "CommentBackground",
  "StringForeground", "StringBackground", "TagTextForeground", "TagTextBackground",
  "TagEntityForeground", "TagEntityBackground", "TagElementNameForeground", "TagElementNameBackground",
  "TagAttributeNameForeground", "TagAttributeNameBackground", "LineNumberForeground", "LineNumberBackground",
  "HDividerLines", "VDividerLines", "HighlightedLine"
} ;

static const char * const FontStyleNames [] =
{
  "Text", "Number", "Keyword", "Operator", "ScopeKeyword", "Comment", "String",
  "TagText", "TagEntity", "TagElementName", "TagAttributeName", "LineNumber"
} ;

static const char * const FontStyleWords [] = { "normal", "bold", "italic", "bold italic", "underline" } ;

// The profile API trims spaces around a value, strips one pair of quotes around it, and cannot hold a line break.
// The find and replace histories are lists of search texts separated by '\n', and a search text may well start with
// a space or be a quoted string, so those two values are escaped: '\' as "\\", a line break as "\n", a carriage
// return as "\r", and a space or quote at either end of the value as "\x20" or "\x22". Plain words read as they are.
CStdString EscapeIniText (const char *Text)
{
  CStdString  out ;
  size_t      n = strlen (Text) ;

  for (size_t i = 0 ; i < n ; i++)
  {
    char c = Text [i] ;
    bool edge = i == 0 || i == n - 1 ;
    if (c == '\\')
      out += "\\\\" ;
    else if (c == '\n')
      out += "\\n" ;
    else if (c == '\r')
      out += "\\r" ;
    else if (edge && (c == ' ' || c == '\t' || c == '"' || c == '\''))
    {
      char hex [8] ;
      sprintf (hex, "\\x%02X", (unsigned char) c) ;
      out += hex ;
    }
    else
      out += c ;
  }
  return (out) ;
}

CStdString UnescapeIniText (const char *Text)
{
  CStdString  out ;

  for (const char *s = Text ; *s != '\0' ; s++)
  {
    if (*s != '\\' || s [1] == '\0')
    {
      out += *s ;
      continue ;
    }
    s++ ;
    if (*s == 'n')
      out += '\n' ;
    else if (*s == 'r')
      out += '\r' ;
    else if (*s == 'x' && isxdigit ((unsigned char) s [1]) && isxdigit ((unsigned char) s [2]))
    {
      char hex [3] = { s [1], s [2], '\0' } ;
      out += (char) strtol (hex, NULL, 16) ;
      s += 2 ;
    }
    else
      out += *s ;                                   // "\\" and any other escaped character
  }
  return (out) ;
}

int ColourCount (void)
{
  return (sizeof (ColourNames) / sizeof (ColourNames [0])) ;
}

const char *ColourName (int Index)
{
  return (Index >= 0 && Index < ColourCount () ? ColourNames [Index] : "") ;
}

int FontStyleCount (void)
{
  return (sizeof (FontStyleNames) / sizeof (FontStyleNames [0])) ;
}

const char *FontStyleName (int Index)
{
  return (Index >= 0 && Index < FontStyleCount () ? FontStyleNames [Index] : "") ;
}

// DPI-NOTE (not verified, needs a measurement): this assumes beta 2 always saw 96 DPI, as it does where Windows
// virtualises DPI for an unaware program (at 175% scaling -11 px gave 8.25 pt, as expected).
// At 125%, older Windows used "XP-style" scaling by default, under which an unaware program sees 120 DPI and would have
// stored a height 25% larger, so the font would migrate 25% too large. To decide: on a Windows 10 / 11 machine set to
// 125% (sign out and in), run beta 2, note its LOGFONT height in HKCU\Software\POV-Ray\v3.8-beta\POV-Edit\Font and the
// font size its font dialog shows; if GetDeviceCaps (LOGPIXELSY) in beta 2 reports 120 there, divide by 120, not 96.
int LogFontHeightToCentiPoints (LONG Height)
{
  // every writer of the registry value was DPI-unaware, so its pixels are 96-DPI pixels: -11 -> 8.25 pt
  // (in 64 bits: a height from a damaged registry value can be anything, and the product must not wrap)
  long long h = Height < 0 ? -(long long) Height : (long long) Height ;
  long long centi = (h * 7200 + 48) / 96 ;
  return (centi > 0x7fffffff ? 0x7fffffff : (int) centi) ;
}

CStdString CentiPointsToText (int Centi)
{
  CStdString  s ;

  if (Centi % 100 == 0)
    s.Format ("%d", Centi / 100) ;
  else if (Centi % 10 == 0)
    s.Format ("%d.%d", Centi / 100, (Centi % 100) / 10) ;
  else
    s.Format ("%d.%02d", Centi / 100, Centi % 100) ;
  return (s) ;
}

int CentiPointsFromText (const char *Text, int defval)
{
  char        *end ;

  if (Text == NULL)
    return (defval) ;
  double pt = strtod (Text, &end) ;
  if (end == Text || pt < 1.0 || pt > 400.0)
    return (defval) ;
  return ((int) (pt * 100.0 + 0.5)) ;
}

CStdString ColourToText (COLORREF Colour)
{
  CStdString  s ;

  if (Colour == CLR_INVALID)
    return (s) ;
  s.Format ("#%02X%02X%02X", GetRValue (Colour), GetGValue (Colour), GetBValue (Colour)) ;
  return (s) ;
}

COLORREF ColourFromText (const char *Text, COLORREF defval)
{
  char        *end ;

  while (*Text == ' ')
    Text++ ;
  if (*Text == '\0')
    return (CLR_INVALID) ;
  if (*Text != '#' || strlen (Text) < 7)
    return (defval) ;
  // six hexadecimal digits and nothing else: strtoul alone would also take a sign, blanks and a 0x prefix
  for (int i = 1 ; i <= 6 ; i++)
    if (!((Text [i] >= '0' && Text [i] <= '9') || (Text [i] >= 'a' && Text [i] <= 'f') || (Text [i] >= 'A' && Text [i] <= 'F')))
      return (defval) ;
  unsigned long v = strtoul (Text + 1, &end, 16) ;
  if (end != Text + 7)
    return (defval) ;
  return (RGB ((v >> 16) & 0xff, (v >> 8) & 0xff, v & 0xff)) ;
}

CStdString FontStyleToText (int Style)
{
  return (CStdString (Style >= 0 && Style <= CODEMAX_FONT_UNDERLINE ? FontStyleWords [Style] : "normal")) ;
}

int FontStyleFromText (const char *Text, int defval)
{
  CStdString  s (Text) ;

  s.Trim () ;
  for (int i = 0 ; i <= CODEMAX_FONT_UNDERLINE ; i++)
    if (_stricmp (s, FontStyleWords [i]) == 0)
      return (i) ;
  return (defval) ;
}

void ColoursToIni (const CodemaxColors *Colours, CEditIni *ini)
{
  const COLORREF *c = (const COLORREF *) Colours ;

  ini->SetSection ("Colours") ;
  for (int i = 0 ; i < ColourCount () ; i++)
    ini->WriteString (ColourNames [i], ColourToText (c [i])) ;
}

void ColoursFromIni (CEditIni *ini, CodemaxColors *Colours, const CodemaxColors *Defaults)
{
  COLORREF       *c = (COLORREF *) Colours ;
  const COLORREF *d = (const COLORREF *) Defaults ;

  ini->SetSection ("Colours") ;
  for (int i = 0 ; i < ColourCount () ; i++)
  {
    CStdString s = ini->ReadString (ColourNames [i], Absent) ;
    c [i] = s == Absent ? d [i] : ColourFromText (s, d [i]) ;
  }
}

void StylesToIni (const CodemaxFontStyles *Styles, CEditIni *ini)
{
  const BYTE *b = (const BYTE *) Styles ;

  ini->SetSection ("Styles") ;
  for (int i = 0 ; i < FontStyleCount () ; i++)
    ini->WriteString (FontStyleNames [i], FontStyleToText (b [i])) ;
}

void StylesFromIni (CEditIni *ini, CodemaxFontStyles *Styles, const CodemaxFontStyles *Defaults)
{
  BYTE       *b = (BYTE *) Styles ;
  const BYTE *d = (const BYTE *) Defaults ;

  ini->SetSection ("Styles") ;
  for (int i = 0 ; i < FontStyleCount () ; i++)
    b [i] = (BYTE) FontStyleFromText (ini->ReadString (FontStyleNames [i], ""), d [i]) ;
}

//------------------------------------------------------------------------------------------------------------------------

CStdString DecodeFilename(CStdString str)
{
  CStdString    result(str);

  // when we save the settings, if the filename contains a comma, we replace
  // it with \x2c, since otherwise it will be counted as a delimiter when read.
  // we do a literal replace of these here (we do not support generic hex values).
  result.Replace("\\x2c", ",");
  return result;
}

CStdString EncodeFilename(CStdString str)
{
  CStdString    result(str);

  // when we save the settings, if the filename contains a comma, we replace
  // it with \x2c, since otherwise it will be counted as a delimiter when read.
  result.Replace(",", "\\x2c");
  return result;
}

CStdString GetNextField (CStdString& str)
{
  int                   pos = str.Find (",") ;
  CStdString            temp ;

  if (pos == -1)
  {
    temp = str ;
    str = "" ;
    return (temp) ;
  }
  temp = str.Left (pos) ;
  str.Delete (0, pos + 1) ;
  return (temp) ;
}

CStdString FileEntry (CCodeMax *e)
{
  const std::string     bookmarks = e->Bookmarks () ;
  CStdString            entry ;

  entry.Format ("%s,%d,%d,%d,%d,%d,%d",
                EncodeFilename (e->m_Tag.LongName).c_str (),
                e->GetLineNo (),
                e->GetColNo (),
                e->GetTopLine (),
                (int) e->GetLanguage (),
                e->GetTabSize (),
                (int) e->GetAutoIndent ()) ;
  if (!bookmarks.empty ())
    entry += ("," + bookmarks).c_str () ;
  return (entry) ;
}

void RestoreFromEntry (CCodeMax *e, CStdString Entry, bool Indentation)
{
  if (Entry == "")
    return ;
  e->SetLineNo (atoi (GetNextField (Entry))) ;
  e->SetColNo (atoi (GetNextField (Entry))) ;
  e->SetTopLine (atoi (GetNextField (Entry))) ;
  e->SetLanguage ((TLanguage) atoi (GetNextField (Entry))) ;
  const int   tabSize = atoi (GetNextField (Entry)) ;
  const int   indent = atoi (GetNextField (Entry)) ;
  if (Indentation)
  {
    e->SetTabSize (tabSize) ;
    e->SetAutoIndent ((TAutoIndent) indent) ;
  }
  e->SetBookmarks (GetNextField (Entry)) ;
}

CStdString GetField (CStdString str, int FieldNo)
{
  CStdString            temp = str ;

  if (FieldNo == 0)
    return (DecodeFilename(GetNextField(temp)));
  while (FieldNo--)
    GetNextField (temp) ;
  return (GetNextField (temp)) ;
}

//------------------------------------------------------------------------------------------------------------------------

void SetDefaultSettings (EditConfigStruct *ec)
{
  ec->AutoIndent = (TAutoIndent) CODEMAX_INDENT_PREVLINE ;
  ec->SyntaxHighlighting = true ;
  ec->WhiteSpaceDisplay = false ;
  ec->TabExpand = true ;
  ec->LeftMarginVisible = true ;
  ec->CaseSensitive = false ;
  ec->WholeWordEnabled = false ;
  ec->DragDropEnabled = true ;
  ec->ColumnSelEnabled = true ;
  ec->RegexpEnabled = false ;
  ec->OvertypeCaret = true ;
  ec->SelBoundsEnabled = false ;
  ec->TabKeywordExpansion = true ;
  ec->ScrollBars = tssBoth ;
  ec->TabSize = 4 ;
  ec->Colours = DefaultColours ;
  ec->FontStyles = DefaultFontStyles ;
  ec->FontFace = DEF_FONTFACE ;
  ec->FontSizeCenti = DEF_FONTSIZECENTI ;
  ec->FontWeight = FW_NORMAL ;
  ec->FontItalic = false ;
  ec->FindMRUList = "" ;
  ec->ReplaceMRUList = "" ;
  SetDefaultDisplay (&ec->Display) ;
}

//------------------------------------------------------------------------------------------------------------------------
// [Display]. Off by default except the brace highlight and the error text.

void SetDefaultDisplay (EditDisplay *d)
{
  memset (d, 0, sizeof (*d)) ;
  d->BraceHighlight = true ;
  d->ShowErrorText = true ;
  d->Zoom = 0 ;
  d->Technology = 0 ;
  d->RegexSyntax = rsBasic ;
}

typedef struct { const char *Name ; size_t Offset ; } DisplayFlag ;

static const DisplayFlag DisplayFlags [] =
{
  { "BraceHighlight",       offsetof (EditDisplay, BraceHighlight) },
  { "ShowErrorText",        offsetof (EditDisplay, ShowErrorText) },
  { "LineNumbers",          offsetof (EditDisplay, LineNumbers) },
  { "FoldMargin",           offsetof (EditDisplay, FoldMargin) },
  { "HighlightCurrentLine", offsetof (EditDisplay, HighlightCurrentLine) },
  { "IndentGuides",         offsetof (EditDisplay, IndentGuides) },
  { "WordWrap",             offsetof (EditDisplay, WordWrap) },
  { "HighlightOccurrences", offsetof (EditDisplay, HighlightOccurrences) },
  { "ChangeHistory",        offsetof (EditDisplay, ChangeHistory) },
  { "ShowLineEnds",         offsetof (EditDisplay, ShowLineEnds) },
  { "CompleteIdentifiers",  offsetof (EditDisplay, CompleteIdentifiers) },
} ;

void DisplayToIni (const EditDisplay *d, CEditIni *ini)
{
  ini->SetSection ("Display") ;
  for (size_t i = 0 ; i < sizeof (DisplayFlags) / sizeof (DisplayFlags [0]) ; i++)
    ini->WriteBool (DisplayFlags [i].Name, *(const bool *) ((const char *) d + DisplayFlags [i].Offset)) ;
  ini->WriteInt ("Zoom", d->Zoom) ;
  ini->WriteInt ("Technology", d->Technology) ;
  ini->WriteString ("RegexSyntax", d->RegexSyntax == rsECMAScript ? "ecmascript" : "basic") ;
}

void DisplayFromIni (CEditIni *ini, EditDisplay *d)
{
  EditDisplay def ;

  SetDefaultDisplay (&def) ;
  ini->SetSection ("Display") ;
  for (size_t i = 0 ; i < sizeof (DisplayFlags) / sizeof (DisplayFlags [0]) ; i++)
    *(bool *) ((char *) d + DisplayFlags [i].Offset) = ini->ReadBool (DisplayFlags [i].Name, *(const bool *) ((const char *) &def + DisplayFlags [i].Offset)) ;
  d->Zoom = ini->ReadInt ("Zoom", def.Zoom) ;
  if (d->Zoom < -10 || d->Zoom > 60)                // Scintilla's own limits (Editor.cxx, SetZoom)
    d->Zoom = def.Zoom ;
  d->Technology = ini->ReadInt ("Technology", def.Technology) == 1 ? 1 : 0 ;
  CStdString regex = ini->ReadString ("RegexSyntax", "basic") ;
  regex.Trim () ;
  d->RegexSyntax = regex.CompareNoCase ("ecmascript") == 0 ? rsECMAScript : rsBasic ;
}

// one file list section: File0, File1 ... in order, empty entries skipped
static void ReadFileList (CEditIni *t, LPCSTR Section, int Max, CStdStringList &List)
{
  char        str [32] ;

  List.Clear () ;
  t->SetSection (Section) ;
  for (int i = 0 ; i < Max ; i++)
  {
    sprintf (str, "File%d", i) ;
    CStdString item = t->ReadString (str, "") ;
    if (item != "")
      List.AppendItem (item) ;
  }
}

void GetSettings (CEditIni *t, EditConfigStruct *ec, bool RestoreFiles)
{
  EditConfigStruct      def ;

  SetDefaultSettings (&def) ;
  t->SetSection ("Editor") ;
  ec->AutoIndent = (TAutoIndent) t->ReadInt ("AutoIndent", def.AutoIndent) ;
  ec->SyntaxHighlighting = t->ReadBool ("SyntaxHighlighting", def.SyntaxHighlighting) ;
  ec->WhiteSpaceDisplay = t->ReadBool ("WhiteSpaceDisplay", def.WhiteSpaceDisplay) ;
  ec->TabExpand = t->ReadBool ("TabExpand", def.TabExpand) ;
  ec->LeftMarginVisible = t->ReadBool ("LeftMarginVisible", def.LeftMarginVisible) ;
  ec->CaseSensitive = t->ReadBool ("CaseSensitive", def.CaseSensitive) ;
  ec->WholeWordEnabled = t->ReadBool ("WholeWordEnabled", def.WholeWordEnabled) ;
  ec->DragDropEnabled = t->ReadBool ("DragDropEnabled", def.DragDropEnabled) ;
  ec->ColumnSelEnabled = t->ReadBool ("ColumnSelEnabled", def.ColumnSelEnabled) ;
  ec->RegexpEnabled = t->ReadBool ("RegexpEnabled", def.RegexpEnabled) ;
  ec->OvertypeCaret = t->ReadBool ("OvertypeCaret", def.OvertypeCaret) ;
  ec->SelBoundsEnabled = t->ReadBool ("SelBoundsEnabled", def.SelBoundsEnabled) ;
  ec->TabKeywordExpansion = t->ReadBool ("TabKeywordExpansion", def.TabKeywordExpansion) ;
  ec->ScrollBars = (TScrollStyle) t->ReadInt ("ScrollBars", def.ScrollBars) ;
  if (ec->ScrollBars < tssNone || ec->ScrollBars > tssBoth)
    ec->ScrollBars = def.ScrollBars ;
  ec->TabSize = t->ReadInt ("TabSize", def.TabSize) ;
  if (ec->TabSize < 1 || ec->TabSize > 64)
    ec->TabSize = def.TabSize ;
  ec->FindMRUList = UnescapeIniText (t->ReadString ("FindHistory", "")) ;
  ec->ReplaceMRUList = UnescapeIniText (t->ReadString ("ReplaceHistory", "")) ;
  UndoAfterSave = t->ReadBool ("UndoAfterSave", true) ;
  AutoReload = t->ReadInt ("AutoReload", 1) ;
  CreateBackups = t->ReadBool ("CreateBackups", true) ;
  // stored in 96-DPI pixels, used in pixels of the editor's DPI
  int pane = t->ReadInt ("SmallMessageWindowSize", 96) ;
  EditStartDragOffset = EditDragOffset = ScaleForDpi (pane, EditCurrentDpi ()) ;
  InitialDir = t->ReadString ("InitialDir", DocumentsPath + "Scenes") ;
  CursorBeyondEOL = t->ReadBool ("CursorBeyondEOL", true) && !ec->SelBoundsEnabled ;
  ShowParseMessages = t->ReadBool ("ShowParseMessages", true) ;
  AutoLoadErrorFile = t->ReadBool ("AutoLoadErrorFile", true) ;
  AutoSaveDelay = t->ReadInt ("AutoSaveTime", 0) * 60 ;
  SetMultiLineTabs (t->ReadBool ("MultiLineTabs", true)) ;   // Window > Tabs in Several Rows

  // the font is kept in points: the same physical size at every DPI, and no LOGFONT pixels to misread
  t->SetSection ("Font") ;
  ec->FontFace = t->ReadString ("Face", def.FontFace) ;
  ec->FontFace.Trim () ;
  if (ec->FontFace.IsEmpty ())
    ec->FontFace = def.FontFace ;
  ec->FontSizeCenti = CentiPointsFromText (t->ReadString ("Size", ""), def.FontSizeCenti) ;
  ec->FontWeight = t->ReadInt ("Weight", def.FontWeight) ;
  if (ec->FontWeight < 1 || ec->FontWeight > 1000)
    ec->FontWeight = def.FontWeight ;
  ec->FontItalic = t->ReadBool ("Italic", def.FontItalic) ;

  ColoursFromIni (t, &ec->Colours, &DefaultColours) ;
  StylesFromIni (t, &ec->FontStyles, &DefaultFontStyles) ;
  DisplayFromIni (t, &ec->Display) ;

  t->SetSection ("Print") ;
  PrintPointSize = t->ReadInt ("PointSize", 9) ;
  PrintUseBorder = t->ReadInt ("UseBorder", 0) ;
  PrintLeftMargin = t->ReadInt ("LeftMargin", -1) ;
  PrintTopMargin = t->ReadInt ("TopMargin", -1) ;
  PrintRightMargin = t->ReadInt ("RightMargin", -1) ;
  PrintBottomMargin = t->ReadInt ("BottomMargin", -1) ;
  PrintUseColor = t->ReadBool ("UseColor", true) ;
  PrintUseFancyText = t->ReadBool ("UseFancyText", false) ;
  PrintUsePageNumbers = t->ReadBool ("UsePageNumbers", true) ;
  PrintUseDateTime = t->ReadBool ("UseDateTime", false) ;
  PrintUseFileName = t->ReadBool ("UseFileName", true) ;
  PrintMarginUnitsMetric = t->ReadBool ("MarginUnitsMetric", false) ;

  ReadFileList (t, "Older Files", MAX_OLDER_FILES, OlderFiles) ;
  ReadFileList (t, "Recent Files", 9, RecentFiles) ;

  if (RestoreFiles)                                 // a reload (ReloadEditorSettings) keeps the tab the user is in
    RestoreOpenFiles (t) ;

  UpdateRecent () ;
  SetMenuState () ;
}

//------------------------------------------------------------------------------------------------------------------------

// Each file is opened at the place where it was left. One that is gone, or that is no longer built into the program, is
// passed over. The tab that was in front is so again, or the one before it if its file was passed over.
void RestoreOpenFiles (CEditIni *t)
{
  char                  str [32] ;
  CCodeMax              *e ;
  CStdString            params ;
  int                   front = 0 ;

  t->SetSection ("Open Files") ;
  int current = t->ReadInt ("CurrentTab", 0) ;      // counts the entries from 1; 0 is the Messages tab
  for (int i = 0 ; i < MAX_EDITORS ; i++)
  {
    sprintf (str, "File%d", i) ;
    params = t->ReadString (str, "") ;
    if (params == "" || params [1] == ',')
      continue ;
    if ((e = CreateNewEditor (DecodeFilename(GetNextField(params)), false, false, false)) == NULL)
      continue ;
    RestoreFromEntry (e, params, false) ;
    if (i < current)
      front = EditorCount ;
  }
  TabCtrl_SetCurSel (hTabWindow, front) ;
}

// whether the file in a tab is opened again the next time: a tab that has no name yet cannot be, and the program's list of
// changes is not, as the program shows it by itself
static bool IsRestorable (CCodeMax *e)
{
  return (e->m_Tag.LongName [0] != '\0' && (!IsBuiltinName (e->m_Tag.LongName) || IsBuiltinInclude (e->m_Tag.LongName))) ;
}

// The files are written in tab order, so a reordered tab strip comes back in the same order. CurrentTab counts the tabs as
// they will be restored: a tab that is not opened again is not counted.
std::vector<std::string> OpenFileLines (void)
{
  std::vector<std::string> lines (1) ;
  CCodeMax                 *e ;
  int                      current = 0 ;

  for (int i = 0, n = 0 ; i < EditorCount ; i++)
  {
    e = Editors [i] ;
    if (!IsRestorable (e))
    {
      // it will not be there the next time: if it is in front, the tab before it is then
      if (e == Editor)
        current = n ;
      continue ;
    }
    if (e == Editor)
      current = n + 1 ;
    lines.push_back ("File" + std::to_string (n++) + "=" + std::string ((LPCSTR) FileEntry (e))) ;
  }
  lines [0] = "CurrentTab=" + std::to_string (current) ;
  return (lines) ;
}

static void WriteFileList (CEditIni *t, LPCSTR Section, int Max, CStdStringList &List)
{
  std::vector<std::string> lines ;
  char                     str [32] ;
  int                      count = List.ItemCount () ;

  for (int i = 0 ; i < count && i < Max ; i++)
  {
    sprintf (str, "File%d=", i) ;
    lines.push_back (str + std::string ((LPCSTR) List [i])) ;
  }
  t->SetSection (Section) ;
  t->WriteSection (lines) ;
}

// The settings sections, [Editor] to [Display], without the file lists. The Preferences write
// these after every change; PutSettings (at exit) writes them and the file lists. A menu command writes only the keys
// it changed (SettingsChange, below), through this function with CEditIni::m_Only.
void PutOptionSettings (CEditIni *t, EditConfigStruct *ec)
{
  if (Editor != NULL)
    Editor->GetConfigFromInstance (ec) ;
  CCodeMax::GetConfigFromCommonSettings (ec) ;

  t->SetSection ("Editor") ;
  t->WriteInt ("Version", EDIT_INI_VERSION) ;
  t->WriteInt ("AutoIndent", ec->AutoIndent) ;
  t->WriteInt ("TabSize", ec->TabSize) ;
  t->WriteBool ("TabExpand", ec->TabExpand) ;
  t->WriteBool ("SyntaxHighlighting", ec->SyntaxHighlighting) ;
  t->WriteBool ("WhiteSpaceDisplay", ec->WhiteSpaceDisplay) ;
  t->WriteBool ("LeftMarginVisible", ec->LeftMarginVisible) ;
  t->WriteInt ("ScrollBars", (int) ec->ScrollBars) ;
  t->WriteBool ("DragDropEnabled", ec->DragDropEnabled) ;
  t->WriteBool ("ColumnSelEnabled", ec->ColumnSelEnabled) ;
  t->WriteBool ("OvertypeCaret", ec->OvertypeCaret) ;
  t->WriteBool ("SelBoundsEnabled", ec->SelBoundsEnabled) ;
  t->WriteBool ("TabKeywordExpansion", ec->TabKeywordExpansion) ;
  t->WriteBool ("CursorBeyondEOL", CursorBeyondEOL) ;
  t->WriteBool ("CaseSensitive", ec->CaseSensitive) ;
  t->WriteBool ("WholeWordEnabled", ec->WholeWordEnabled) ;
  t->WriteBool ("RegexpEnabled", ec->RegexpEnabled) ;
  t->WriteInt ("AutoSaveTime", AutoSaveDelay / 60) ;
  t->WriteBool ("MultiLineTabs", GetMultiLineTabs ()) ;
  t->WriteInt ("AutoReload", AutoReload) ;
  t->WriteBool ("UndoAfterSave", UndoAfterSave) ;
  t->WriteBool ("CreateBackups", CreateBackups) ;
  t->WriteBool ("ShowParseMessages", ShowParseMessages) ;
  t->WriteBool ("AutoLoadErrorFile", AutoLoadErrorFile) ;
  t->WriteInt ("SmallMessageWindowSize", UnscaleForDpi (EditDragOffset, EditCurrentDpi ())) ;
  t->WriteString ("InitialDir", InitialDir) ;
  t->WriteString ("FindHistory", EscapeIniText (ec->FindMRUList)) ;
  t->WriteString ("ReplaceHistory", EscapeIniText (ec->ReplaceMRUList)) ;

  t->SetSection ("Font") ;
  t->WriteString ("Face", ec->FontFace) ;
  t->WriteString ("Size", CentiPointsToText (ec->FontSizeCenti)) ;
  t->WriteInt ("Weight", ec->FontWeight) ;
  t->WriteBool ("Italic", ec->FontItalic) ;

  ColoursToIni (&ec->Colours, t) ;
  StylesToIni (&ec->FontStyles, t) ;
  DisplayToIni (&ec->Display, t) ;

  t->SetSection ("Print") ;
  t->WriteInt ("PointSize", PrintPointSize) ;
  t->WriteInt ("UseBorder", PrintUseBorder) ;
  t->WriteInt ("LeftMargin", PrintLeftMargin) ;
  t->WriteInt ("TopMargin", PrintTopMargin) ;
  t->WriteInt ("RightMargin", PrintRightMargin) ;
  t->WriteInt ("BottomMargin", PrintBottomMargin) ;
  t->WriteBool ("UseColor", PrintUseColor) ;
  t->WriteBool ("UseFancyText", PrintUseFancyText) ;
  t->WriteBool ("UsePageNumbers", PrintUsePageNumbers) ;
  t->WriteBool ("UseDateTime", PrintUseDateTime) ;
  t->WriteBool ("UseFileName", PrintUseFileName) ;
  t->WriteBool ("MarginUnitsMetric", PrintMarginUnitsMetric) ;
}

void PutSettings (CEditIni *t, EditConfigStruct *ec)
{
  PutOptionSettings (t, ec) ;

  // a /NORESTORE run (a batch render, say) did not open the user's files, so it must not replace the list
  // the next normal start restores
  if (!EditNoRestore)
  {
    std::vector<std::string> lines = OpenFileLines () ;
    t->SetSection ("Open Files") ;
    t->WriteSection (lines) ;
  }

  UpdateRecent () ;
  WriteFileList (t, "Recent Files", 9, RecentFiles) ;
  WriteFileList (t, "Older Files", MAX_OLDER_FILES, OlderFiles) ;
}

//------------------------------------------------------------------------------------------------------------------------
// A setting changed by a command (the display's switches, the auto-indent, Print ..., the Find dialog's options and the
// others) is written as soon as the command has run, as the Preferences dialog writes its own, through
// PutOptionSettings, so that a crash, a killed process or a second instance does not lose it. Only the keys the command
// changed are written: a choice writes nothing the user did not choose (the open-file lists, the find history and the
// other state wait for the next render's start or the exit; a new file gets no defaults), and a dialog that was
// canceled, or a value set again as it was, writes nothing. The same holds in an unattended start (/EXIT, /DEMO,
// /BENCHMARK): a choice made in its menus is the user's and is saved.

// the values PutOptionSettings would write now for Keys, taken from the current editor as it does (EditConfig itself
// is left as it is)
static std::map<std::string, std::string> SettingValues (const std::vector<std::string> &Keys)
{
  std::map<std::string, std::string> values ;
  EditConfigStruct                   ec = EditConfig ;
  CEditIni                           ini (EditIniFile (EDIT_INI_NAME), "Editor") ;

  ini.m_Only = &Keys ;
  ini.m_Capture = &values ;
  PutOptionSettings (&ini, &ec) ;
  return (values) ;
}

bool SettingsWriteKeys (const std::vector<std::string> &Keys)
{
  CEditIni ini (EditIniFile (EDIT_INI_NAME), "Editor") ;

  ini.m_Only = &Keys ;
  PutOptionSettings (&ini, &EditConfig) ;
  return (ini.m_Failures == 0) ;
}

SettingsChange::SettingsChange (const char * const *Keys)
{
  for (const char * const *k = Keys ; k != NULL && *k != NULL ; k++)
    m_Keys.push_back (*k) ;
  if (!m_Keys.empty ())
    m_Before = SettingValues (m_Keys) ;
}

void SettingsChange::Write (void)
{
  std::vector<std::string> changed ;

  if (m_Keys.empty ())
    return ;
  std::map<std::string, std::string> after = SettingValues (m_Keys) ;
  for (std::map<std::string, std::string>::const_iterator i = after.begin () ; i != after.end () ; i++)
  {
    std::map<std::string, std::string>::const_iterator b = m_Before.find (i->first) ;
    if (b == m_Before.end () || b->second != i->second)
      changed.push_back (i->first) ;
  }
  if (!changed.empty ())
    SettingsWriteKeys (changed) ;
}

//------------------------------------------------------------------------------------------------------------------------
// One-time migration from the registry key POV-Edit (read-only; the registry is never written)

// The versions ("v3.7") whose key may be read, in order, ending in NULL: the host names the one whose settings the
// user took over at this start, or none.
extern "C" void SetInheritVersions (const char * const *Versions)
{
  InheritVersions = Versions ;
}

// The files that are left out of the lists taken over, with their full names: the lists of changes of older versions,
// which their installers and the program itself had put among the open and the recent files. The host knows the folders.
extern "C" void SetUnwantedFiles (const std::vector<std::string> &Files)
{
  UnwantedFiles = Files ;
}

static bool ReadKeyValues (HKEY Parent, LPCSTR SubKey, LegacyValues &Out)
{
  HKEY        key ;
  char        name [256] ;
  DWORD       nameLen ;
  DWORD       type ;
  DWORD       dataLen ;
  std::vector<BYTE> data (65536) ;

  if (RegOpenKeyEx (Parent, SubKey, 0, KEY_READ, &key) != ERROR_SUCCESS)
    return (false) ;
  for (DWORD i = 0 ; ; i++)
  {
    nameLen = sizeof (name) ;
    dataLen = (DWORD) data.size () ;
    LONG r = RegEnumValue (key, i, name, &nameLen, NULL, &type, &data [0], &dataLen) ;
    if (r == ERROR_NO_MORE_ITEMS)
      break ;
    if (r != ERROR_SUCCESS)
      continue ;
    LegacyValue v ;
    v.Type = type ;
    v.Data.assign ((const char *) &data [0], dataLen) ;
    if (type == REG_SZ && !v.Data.empty () && v.Data [v.Data.size () - 1] == '\0')
      v.Data.resize (strlen (v.Data.c_str ())) ;
    Out [name] = v ;
  }
  RegCloseKey (key) ;
  return (true) ;
}

bool ReadLegacyEditKey (const char *Version, LegacyEditSettings *Out)
{
  HKEY        key ;
  CStdString  path = EditRegistryBase + "\\" + Version + "\\POV-Edit" ;

  if (EditNoEarlierInstallation)
    return (false) ;
  if (RegOpenKeyEx (HKEY_CURRENT_USER, path, 0, KEY_READ, &key) != ERROR_SUCCESS)
    return (false) ;
  ReadKeyValues (key, NULL, Out->Main) ;
  ReadKeyValues (key, "Open", Out->Open) ;
  ReadKeyValues (key, "Recent", Out->Recent) ;
  ReadKeyValues (key, "Older", Out->Older) ;
  RegCloseKey (key) ;
  return (true) ;
}

// The first of the versions inherited from (SetInheritVersions; MigrateEditorSettings' order) whose POV-Edit key has a
// KeyBindings value, of whatever type: a value that is not binary is not passed over for an older one. Read only.
bool ReadLegacyKeyBindings (std::string *Version, std::string *Blob, DWORD *Type)
{
  std::vector<std::string> versions ;

  if (EditNoEarlierInstallation)
    return (false) ;
  for (const char * const *v = InheritVersions ; v != NULL && *v != NULL ; v++)
    versions.push_back (*v) ;
  for (size_t i = 0 ; i < versions.size () ; i++)
  {
    HKEY        key ;
    CStdString  path = EditRegistryBase + "\\" + versions [i].c_str () + "\\POV-Edit" ;
    if (RegOpenKeyEx (HKEY_CURRENT_USER, path, 0, KEY_READ, &key) != ERROR_SUCCESS)
      continue ;
    DWORD type = 0 ;
    DWORD size = 0 ;
    LONG r = RegQueryValueEx (key, "KeyBindings", NULL, &type, NULL, &size) ;
    if (r == ERROR_SUCCESS)
    {
      std::vector<BYTE> data (size + 1) ;
      r = RegQueryValueEx (key, "KeyBindings", NULL, &type, &data [0], &size) ;
      if (r == ERROR_SUCCESS)
      {
        RegCloseKey (key) ;
        *Version = versions [i] ;
        *Type = type ;
        Blob->assign ((const char *) &data [0], size) ;
        return (true) ;
      }
    }
    RegCloseKey (key) ;
  }
  return (false) ;
}

static const LegacyValue *FindLegacy (const LegacyValues &Values, LPCSTR Name, DWORD Type)
{
  LegacyValues::const_iterator it = Values.find (Name) ;
  if (it == Values.end () || it->second.Type != Type)
    return (NULL) ;
  if (Type == REG_DWORD && it->second.Data.size () != sizeof (DWORD))
    return (NULL) ;
  return (&it->second) ;
}

// The lines of one list of files, taken over without its gaps and without the files of SetUnwantedFiles. Tab is the number
// of the tab in front (0 is the message window), changed so that the same file stays there.
static std::vector<std::string> MigrateList (const LegacyValues &Values, LPCSTR Prefix, int Max, unsigned &Tab)
{
  std::vector<std::string> entries ;
  char                     str [32] ;

  for (int i = 0 ; i < Max ; i++)
  {
    sprintf (str, "%s%d", Prefix, i) ;
    const LegacyValue *v = FindLegacy (Values, str, REG_SZ) ;
    if (v != NULL && !v->Data.empty ())
      entries.push_back (v->Data) ;
  }
  povwin::RemoveFromFileList (entries, UnwantedFiles, Tab) ;
  for (size_t i = 0 ; i < entries.size () ; i++)
  {
    sprintf (str, "File%d=", (int) i) ;
    entries [i].insert (0, str) ;
  }
  return (entries) ;
}

void WriteMigratedSettings (const LegacyEditSettings &In, LPCSTR IniFile)
{
  // the DWORD values that keep their names in [Editor]; the dropped ones (SmoothScrolling, LineToolTips, UndoLimit,
  // PreserveCase, H/VSplitterEnabled, KeyBindings, Macro\*) are simply not listed
  static const char * const Scalars [] =
  {
    "AutoIndent", "TabSize", "TabExpand", "SyntaxHighlighting", "WhiteSpaceDisplay", "LeftMarginVisible", "ScrollBars",
    "DragDropEnabled", "ColumnSelEnabled", "OvertypeCaret", "SelBoundsEnabled", "TabKeywordExpansion", "CursorBeyondEOL",
    "CaseSensitive", "WholeWordEnabled", "RegexpEnabled", "AutoSaveTime", "AutoReload", "UndoAfterSave", "CreateBackups",
    "ShowParseMessages", "AutoLoadErrorFile", "SmallMessageWindowSize", NULL
  } ;
  static const char * const PrintValues [] =
  {
    "PointSize", "UseBorder", "LeftMargin", "TopMargin", "RightMargin", "BottomMargin", "UseColor", "UseFancyText",
    "UsePageNumbers", "UseDateTime", "UseFileName", "MarginUnitsMetric", NULL
  } ;
  const LegacyValue        *v ;
  CEditIni                 ini (IniFile, "Editor") ;
  std::vector<std::string> lines ;
  char                     str [64] ;

  ini.CreateWithHeader () ;
  ini.WriteInt ("Version", EDIT_INI_VERSION) ;
  for (int i = 0 ; Scalars [i] != NULL ; i++)
    if ((v = FindLegacy (In.Main, Scalars [i], REG_DWORD)) != NULL)
      ini.WriteInt (Scalars [i], *(const int *) v->Data.data ()) ;     // SmallMessageWindowSize: 96-DPI pixels already
  if ((v = FindLegacy (In.Main, "InitialDir", REG_SZ)) != NULL)
    ini.WriteString ("InitialDir", v->Data.c_str ()) ;
  if ((v = FindLegacy (In.Main, "FindMRUList", REG_SZ)) != NULL)
    ini.WriteString ("FindHistory", v->Data == "<empty>" ? "" : EscapeIniText (v->Data.c_str ())) ;
  if ((v = FindLegacy (In.Main, "ReplaceMRUList", REG_SZ)) != NULL)
    ini.WriteString ("ReplaceHistory", v->Data == "<empty>" ? "" : EscapeIniText (v->Data.c_str ())) ;

  if ((v = FindLegacy (In.Main, "Font", REG_BINARY)) != NULL && v->Data.size () == sizeof (LOGFONTA))
  {
    const LOGFONTA *lf = (const LOGFONTA *) v->Data.data () ;
    char face [LF_FACESIZE + 1] ;
    memcpy (face, lf->lfFaceName, LF_FACESIZE) ;
    face [LF_FACESIZE] = '\0' ;
    ini.SetSection ("Font") ;
    ini.WriteString ("Face", face) ;
    ini.WriteString ("Size", CentiPointsToText (LogFontHeightToCentiPoints (lf->lfHeight))) ;
    ini.WriteInt ("Weight", lf->lfWeight != 0 ? lf->lfWeight : FW_NORMAL) ;
    ini.WriteBool ("Italic", lf->lfItalic != 0) ;
  }
  if ((v = FindLegacy (In.Main, "Colours", REG_BINARY)) != NULL && v->Data.size () == sizeof (CodemaxColors))
    ColoursToIni ((const CodemaxColors *) v->Data.data (), &ini) ;
  if ((v = FindLegacy (In.Main, "FontStyles", REG_BINARY)) != NULL && v->Data.size () == sizeof (CodemaxFontStyles))
    StylesToIni ((const CodemaxFontStyles *) v->Data.data (), &ini) ;

  ini.SetSection ("Print") ;
  for (int i = 0 ; PrintValues [i] != NULL ; i++)
  {
    sprintf (str, "Print%s", PrintValues [i]) ;
    if ((v = FindLegacy (In.Main, str, REG_DWORD)) != NULL)
      ini.WriteInt (PrintValues [i], *(const int *) v->Data.data ()) ;
  }

  unsigned tab = 0 ;
  unsigned none = 0 ;                               // the recent and the older files have no tab
  if ((v = FindLegacy (In.Main, "CurrentTab", REG_DWORD)) != NULL)
    tab = *(const unsigned *) v->Data.data () ;
  lines = MigrateList (In.Open, "Open", MAX_EDITORS, tab) ;
  sprintf (str, "CurrentTab=%d", (int) tab) ;
  lines.insert (lines.begin (), str) ;
  ini.SetSection ("Open Files") ;
  ini.WriteSection (lines) ;
  ini.SetSection ("Recent Files") ;
  ini.WriteSection (MigrateList (In.Recent, "Recent", 9, none)) ;
  ini.SetSection ("Older Files") ;
  ini.WriteSection (MigrateList (In.Older, "Older", MAX_OLDER_FILES, none)) ;
}

void WriteDefaultSettingsFile (LPCSTR IniFile, LPCSTR DocsPath)
{
  // what CloneOptions put into the registry for a new user: the files opened at the first start
  static const char * const StartFiles [] =
  {
    "%sscenes\\advanced\\biscuit.pov,1,1,0,6,8,2",
    "%sscenes\\advanced\\woodbox.pov,1,1,0,6,8,2",
    "%sscenes\\realtime\\afterglow\\afterglow.pov,1,1,0,6,8,2"
  } ;
  CEditIni                 ini (IniFile, "Editor") ;
  std::vector<std::string> open, recent ;
  char                     str [_MAX_PATH + 64] ;

  ini.CreateWithHeader () ;
  ini.WriteInt ("Version", EDIT_INI_VERSION) ;
  ini.SetSection ("Font") ;
  ini.WriteString ("Face", DEF_FONTFACE) ;
  ini.WriteString ("Size", CentiPointsToText (DEF_FONTSIZECENTI)) ;
  open.push_back ("CurrentTab=0") ;
  for (int i = 0 ; i < (int) (sizeof (StartFiles) / sizeof (StartFiles [0])) ; i++)
  {
    sprintf (str, "File%d=", i) ;
    std::string prefix (str) ;
    _snprintf (str, sizeof (str) - 1, StartFiles [i], DocsPath) ;
    str [sizeof (str) - 1] = '\0' ;
    open.push_back (prefix + str) ;
    recent.push_back (prefix + str) ;
  }
  ini.SetSection ("Open Files") ;
  ini.WriteSection (open) ;
  ini.SetSection ("Recent Files") ;
  ini.WriteSection (recent) ;
}

CStdString MigrateEditorSettings (LPCSTR IniFile)
{
  LegacyEditSettings legacy ;

  // Only the versions the host names (SetInheritVersions): the one whose settings the user took over at this start.
  // This version's own key is among them when that was a beta of this generation, which kept its editor settings there.
  for (const char * const *v = InheritVersions ; v != NULL && *v != NULL ; v++)
  {
    if (ReadLegacyEditKey (*v, &legacy))
    {
      WriteMigratedSettings (legacy, IniFile) ;
      return (CStdString (*v)) ;
    }
  }
  WriteDefaultSettingsFile (IniFile, DocumentsPath) ;
  return (CStdString ()) ;
}
