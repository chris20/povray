//******************************************************************************
///
/// @file windows/cmedit/settings.h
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

#ifndef __SETTINGS_H__
#define __SETTINGS_H__

#define MAX_OLDER_FILES           32
#define MAX_KEYWORDS              1024
#define CMD_NEXT_KEYWORD          (CODEMAX_USER_BASE)
#define CMD_PREV_KEYWORD          (CODEMAX_USER_BASE + 1)

#define DEF_CLRWINDOW             CLR_INVALID
#define DEF_CLRLEFTMARGIN         RGB (0, 255, 255)
#define DEF_CLRBOOKMARK           CLR_INVALID
#define DEF_CLRBOOKMARKBK         CLR_INVALID
#define DEF_CLRTEXT               RGB (0, 0, 0)
#define DEF_CLRTEXTBK             CLR_INVALID
#define DEF_CLRNUMBER             RGB (0, 128, 128)
#define DEF_CLRNUMBERBK           CLR_INVALID
#define DEF_CLRKEYWORD            RGB (128, 0, 128)
#define DEF_CLRKEYWORDBK          CLR_INVALID
#define DEF_CLROPERATOR           RGB (255, 0, 0)
#define DEF_CLROPERATORBK         CLR_INVALID
#define DEF_CLRSCOPEKEYWORD       RGB (0, 0, 255)
#define DEF_CLRSCOPEKEYWORDBK     CLR_INVALID
#define DEF_CLRCOMMENT            RGB (0, 128, 0)
#define DEF_CLRCOMMENTBK          CLR_INVALID
#define DEF_CLRSTRING             RGB (255, 0, 0)
#define DEF_CLRSTRINGBK           CLR_INVALID
#define DEF_CLRTAGTEXT            RGB (0, 0, 0)
#define DEF_CLRTAGTEXTBK          CLR_INVALID
#define DEF_CLRTAGENT             RGB (255, 0, 0)
#define DEF_CLRTAGENTBK           CLR_INVALID
#define DEF_CLRTAGELEMNAME        RGB (128, 0, 0)
#define DEF_CLRTAGELEMNAMEBK      CLR_INVALID
#define DEF_CLRTAGATTRNAME        RGB (0, 0, 255)
#define DEF_CLRTAGATTRNAMEBK      CLR_INVALID
#define DEF_CLRLINENUMBER         RGB (0, 0, 0)
#define DEF_CLRLINENUMBERBK       RGB (255, 255, 255)
#define DEF_CLRHDIVIDERLINES      CLR_INVALID
#define DEF_CLRVDIVIDERLINES      CLR_INVALID
#define DEF_CLRHIGHLIGHTEDLINE    RGB (255, 255, 0)

#define CJC_CLRWINDOW             RGB (0, 0, 0)
#define CJC_CLRLEFTMARGIN         RGB (128, 0, 0)
#define CJC_CLRBOOKMARK           RGB (255, 255, 0)
#define CJC_CLRBOOKMARKBK         CLR_INVALID
#define CJC_CLRTEXT               RGB (255, 255, 255)
#define CJC_CLRTEXTBK             CLR_INVALID
#define CJC_CLRNUMBER             RGB (0, 255, 0)
#define CJC_CLRNUMBERBK           CLR_INVALID
#define CJC_CLRKEYWORD            RGB (0, 255, 255)
#define CJC_CLRKEYWORDBK          CLR_INVALID
#define CJC_CLROPERATOR           RGB (0, 255, 255)
#define CJC_CLROPERATORBK         CLR_INVALID
#define CJC_CLRSCOPEKEYWORD       RGB (0, 255, 0)
#define CJC_CLRSCOPEKEYWORDBK     CLR_INVALID
#define CJC_CLRCOMMENT            RGB (255, 255, 0)
#define CJC_CLRCOMMENTBK          CLR_INVALID
#define CJC_CLRSTRING             RGB (255, 255, 0)
#define CJC_CLRSTRINGBK           CLR_INVALID
#define CJC_CLRTAGTEXT            RGB (0, 255, 255)
#define CJC_CLRTAGTEXTBK          CLR_INVALID
#define CJC_CLRTAGENT             RGB (255, 0, 0)
#define CJC_CLRTAGENTBK           CLR_INVALID
#define CJC_CLRTAGELEMNAME        RGB (255, 255, 0)
#define CJC_CLRTAGELEMNAMEBK      CLR_INVALID
#define CJC_CLRTAGATTRNAME        RGB (0, 255, 255)
#define CJC_CLRTAGATTRNAMEBK      CLR_INVALID
#define CJC_CLRLINENUMBER         RGB (255, 255, 255)
#define CJC_CLRLINENUMBERBK       RGB (0, 0, 0)
#define CJC_CLRHDIVIDERLINES      CLR_INVALID
#define CJC_CLRVDIVIDERLINES      CLR_INVALID
#define CJC_CLRHIGHLIGHTEDLINE    RGB (0, 0, 255)

#define DEF_FSKEYWORD             CODEMAX_FONT_NORMAL
#define DEF_FSCOMMENT             CODEMAX_FONT_NORMAL
#define DEF_FSOPERATOR            CODEMAX_FONT_NORMAL
#define DEF_FSSCOPEKEYWORD        CODEMAX_FONT_NORMAL
#define DEF_FSSTRING              CODEMAX_FONT_NORMAL
#define DEF_FSTEXT                CODEMAX_FONT_NORMAL
#define DEF_FSNUMBER              CODEMAX_FONT_NORMAL
#define DEF_FSTAGTEXT             CODEMAX_FONT_NORMAL
#define DEF_FSTAGENT              CODEMAX_FONT_NORMAL
#define DEF_FSTAGELEMNAME         CODEMAX_FONT_NORMAL
#define DEF_FSTAGATTRNAME         CODEMAX_FONT_NORMAL
#define DEF_FSLINENUMBER          CODEMAX_FONT_NORMAL

#include <string>
#include <vector>
#include <map>

#define EDIT_INI_NAME             "pvedit.ini"

// a profile-API value read in full, however long (the buffer grows; GetPrivateProfileString itself would cut it at
// the buffer's size)
std::string ProfileString (LPCSTR File, LPCSTR Section, LPCSTR Name, LPCSTR Default) ;
#define EDIT_INI_VERSION          1
#define DEF_FONTFACE              "Lucida Console"
#define DEF_FONTSIZECENTI         825       // 8.25 pt: the 11 pixels beta 2 drew at 100% (its LOGFONT height was -11)

// The editor's settings file, pvedit.ini (it replaces the registry key POV-Edit, which is read once to
// migrate and never written). A thin layer over the profile API: one file, one current section. Every Write* first
// reads the value and does nothing when it is unchanged, so an untouched setting never rewrites the file, and
// comments and the order of keys put in by hand are left alone.
class CEditIni
{
public:
  CStdString m_File ;
  CStdString m_Section ;
  int        m_Writes ;                     // writes actually made (a test checks that a second save makes none)
  int        m_Failures ;                   // writes that failed (each also reported, once per file per run)
  // not NULL: only these keys are written, "Section/Key" or "Section/*" for every key of a section (SettingsWriteKeys)
  const std::vector<std::string> *m_Only ;
  // not NULL: each value that would be written is noted here under "Section/Key" instead, and the file is left alone
  std::map<std::string, std::string> *m_Capture ;

public:
  CEditIni (LPCSTR File, LPCSTR Section) ;
  void SetSection (LPCSTR Section) { m_Section = Section ; }
  bool Wanted (LPCSTR Name) ;                                  // Name, in the current section, is one m_Only lets through
  bool Exists (void) ;
  bool HasValue (LPCSTR Name) ;
  int ReadInt (LPCSTR Name, int defval) ;
  bool ReadBool (LPCSTR Name, bool defval) ;
  CStdString ReadString (LPCSTR Name, LPCSTR defval) ;
  bool WriteInt (LPCSTR Name, int val) ;
  bool WriteBool (LPCSTR Name, bool val) ;
  bool WriteString (LPCSTR Name, LPCSTR data) ;
  bool DeleteValue (LPCSTR Name) ;
  std::vector<std::string> ReadSection (void) ;                 // "key=value" lines, comments left out
  bool WriteSection (const std::vector<std::string> &Lines) ;  // replaces the section; skipped when equal
  bool CreateWithHeader (void) ;                               // writes the comment header if the file is absent
  bool Failed (void) ;                                         // count and report a failed write; returns false
} ;

typedef struct _EditConfigStruct
{
  TAutoIndent           AutoIndent ;
  bool                  SyntaxHighlighting ;
  bool                  WhiteSpaceDisplay ;
  bool                  TabExpand ;
  bool                  LeftMarginVisible ;
  bool                  CaseSensitive ;
  bool                  WholeWordEnabled ;
  bool                  DragDropEnabled ;
  bool                  ColumnSelEnabled ;
  bool                  RegexpEnabled ;
  bool                  OvertypeCaret ;
  bool                  SelBoundsEnabled ;
  bool                  TabKeywordExpansion ;
  TScrollStyle          ScrollBars ;
  int                   TabSize ;
  CodemaxColors         Colours ;
  CodemaxFontStyles     FontStyles ;
  CStdString            FontFace ;                // [Font] Face
  int                   FontSizeCenti ;           // [Font] Size, in hundredths of a point (825 = 8.25 pt)
  int                   FontWeight ;              // [Font] Weight, 100-900
  bool                  FontItalic ;              // [Font] Italic
  CStdString            FindMRUList ;
  CStdString            ReplaceMRUList ;
  EditDisplay           Display ;                 // [Display]
} EditConfigStruct ;

CStdString GetNextField (CStdString& str) ;
CStdString GetField (CStdString str, int FieldNo = 0) ;
CStdString EncodeFilename(CStdString str);
// A file in the lists of the open, the recent and the older ones: its name, where it was left, and its bookmarks if it has any.
CStdString FileEntry (CCodeMax *e) ;
// Puts a file back to where it was left. Entry is what follows the name; one of an earlier version has no bookmarks. With
// Indentation the file also gets the tab size and the kind of indentation that it had, instead of what the settings say now.
void RestoreFromEntry (CCodeMax *e, CStdString Entry, bool Indentation) ;
CStdString DecodeFilename(CStdString str);
void GetSettings (CEditIni *t, EditConfigStruct *ec, bool RestoreFiles) ;
void PutSettings (CEditIni *t, EditConfigStruct *ec) ;
void RestoreOpenFiles (CEditIni *t) ;                         // the files of [Open Files], in tabs
std::vector<std::string> OpenFileLines (void) ;               // the lines of [Open Files] for the tabs there are
void PutOptionSettings (CEditIni *t, EditConfigStruct *ec) ;   // [Editor] to [Display] only (the Preferences)
bool SettingsWriteKeys (const std::vector<std::string> &Keys) ; // PutOptionSettings for these keys only ("Section/Key")

// A setting changed from a menu, a key or a dialog the menu opens: the values of the keys the command can change are
// taken when this is made, and Write, after the command, writes those whose value is now different, and nothing else
class SettingsChange
{
public:
  SettingsChange (const char * const *Keys) ;                  // NULL-terminated "Section/Key" or "Section/*"; NULL: none
  void Write (void) ;

private:
  std::vector<std::string>           m_Keys ;
  std::map<std::string, std::string> m_Before ;
} ;

void SetDefaultSettings (EditConfigStruct *ec) ;               // the values GetSettings uses for missing keys

extern bool ShowParseMessages ;                                // the message pane opens when a render starts or fails
extern bool AutoLoadErrorFile ;                                // and the file with the error is opened
extern bool CursorBeyondEOL ;                                  // the caret may stand behind a line's end; never with SelBoundsEnabled

// set by RestoreState from the /NORESTORE switch; PutSettings then leaves [Open Files] as it is
extern bool EditNoRestore ;

// ---- pure converters (no registry, no file, so tests can call them) --------------------------------------------
int LogFontHeightToCentiPoints (LONG Height) ;                  // a LOGFONT height from a DPI-unaware writer: |h| * 7200 / 96
CStdString CentiPointsToText (int Centi) ;                     // 825 -> "8.25", 1200 -> "12", 850 -> "8.5"
int CentiPointsFromText (const char *Text, int defval) ;       // "8.25" -> 825; defval if unreadable or out of range
CStdString ColourToText (COLORREF Colour) ;                    // "#RRGGBB"; CLR_INVALID -> ""
COLORREF ColourFromText (const char *Text, COLORREF defval) ;  // "" -> CLR_INVALID; defval if unreadable
CStdString FontStyleToText (int Style) ;                       // "normal", "bold", "italic", "bold italic", "underline"
int FontStyleFromText (const char *Text, int defval) ;
CStdString EscapeIniText (const char *Text) ;                 // a value the profile API keeps intact (see settings.cpp)
CStdString UnescapeIniText (const char *Text) ;
int ColourCount (void) ;                                        // 31
const char *ColourName (int Index) ;                           // the CodemaxColors member names, in order
int FontStyleCount (void) ;                                     // 12
const char *FontStyleName (int Index) ;                        // the CodemaxFontStyles member names, in order
void SetDefaultDisplay (EditDisplay *d) ;                                     // [Display] defaults
void DisplayToIni (const EditDisplay *d, CEditIni *ini) ;                     // [Display]
void DisplayFromIni (CEditIni *ini, EditDisplay *d) ;                         // missing or bad values: the defaults
void ColoursToIni (const CodemaxColors *Colours, CEditIni *ini) ;              // [Colours]
void ColoursFromIni (CEditIni *ini, CodemaxColors *Colours, const CodemaxColors *Defaults) ;
void StylesToIni (const CodemaxFontStyles *Styles, CEditIni *ini) ;           // [Styles]
void StylesFromIni (CEditIni *ini, CodemaxFontStyles *Styles, const CodemaxFontStyles *Defaults) ;

// ---- one-time migration from the registry -----------------------------------------------------------------------
// The registry values of one POV-Edit key and its Open, Recent and Older subkeys, as read (read-only) by
// ReadLegacyEditKey. Names compare without regard to case, as the registry's do.
struct LegacyValue { DWORD Type ; std::string Data ; } ;
struct LessNoCase { bool operator() (const std::string &a, const std::string &b) const { return _stricmp (a.c_str (), b.c_str ()) < 0 ; } } ;
typedef std::map<std::string, LegacyValue, LessNoCase> LegacyValues ;
struct LegacyEditSettings { LegacyValues Main, Open, Recent, Older ; } ;

extern CStdString EditRegistryBase ;           // "Software\POV-Ray"; a test can point it at a key that does not exist
bool ReadLegacyEditKey (const char *Version, LegacyEditSettings *Out) ;      // KEY_READ only
// the old editor's KeyBindings value: the first of this version and the versions inherited from that has one, of any
// registry type (Type); KEY_READ only
bool ReadLegacyKeyBindings (std::string *Version, std::string *Blob, DWORD *Type) ;
extern bool EditNoEarlierInstallation ;          // no settings were taken over: neither of the two above reads the registry
extern bool EditMayCreate ;                      // false in an unattended start: no settings folder or file is made
extern CStdString EditSettingsFolder ;           // pvengine.ini's folder (SetSettingsFolder)
// the daily backup of a settings file before it is changed (the host calls it too), and the editor's writes with it
extern "C" void SettingsFileBackup (const char *File) ;

// how many copies of each file it keeps, unless [General] SettingsBackups of pvengine.ini says another number
const int SettingsBackupsDefault = 14 ;
extern "C" void SettingsFileCreateWithHeader (const char *File) ;   // pvedit.ini's comment header, if it is absent
BOOL SettingsWriteString (LPCSTR Section, LPCSTR Name, LPCSTR Value, LPCSTR File) ;
BOOL SettingsWriteSection (LPCSTR Section, LPCSTR Lines, LPCSTR File) ;
void WriteMigratedSettings (const LegacyEditSettings &In, LPCSTR IniFile) ;  // file only
void WriteDefaultSettingsFile (LPCSTR IniFile, LPCSTR DocumentsPath) ;       // no key anywhere: defaults + start-up files
CStdString MigrateEditorSettings (LPCSTR IniFile) ;          // returns the version migrated from, "" for the defaults
extern "C" void SetInheritVersions (const char * const *Versions) ;   // the host's TakenOverVersions (NULL-terminated)
extern "C" void SetUnwantedFiles (const std::vector<std::string> &Files) ;   // left out of the lists of files taken over

#endif
