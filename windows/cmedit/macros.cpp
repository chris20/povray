//******************************************************************************
///
/// @file windows/cmedit/macros.cpp
///
/// Keystroke macros: recording through SCN_MACRORECORD, playback, ten named
/// slots and the last recording in pvedit-macros.ini.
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
#include "keymap.h"
#include "menusupport.h"
#include "eventhandlers.h"
#include "editorinterface.h"
#include "dialogs.h"
#include "editcmds.h"
#include "settings.h"
#include "..\pvcommands.h"
#include "..\pvedit.h"

#include <string>
#include <vector>

// How a recording is built (the double-recording rule):
//   Scintilla reports every recordable message while recording, including the ones cmedit itself sends. Every host
//   action therefore runs inside HostAction (HostActionDepth > 0), and SCN_MACRORECORD is ignored while it does. A host
//   action on the whitelist (EditCommands [].Macro) is recorded once, by name, as a Cmd step; a search as one Find or
//   Replace step holding its text and options. Typed text arrives as SCI_REPLACESEL and becomes Text steps (merged);
//   the CR and LF of a new line become one "Sci NewLine". Auto-indent is not recorded: playback's NewLine does it again.
//   Undo and Redo are not recorded (Scintilla does not report them), nor is a text of the Insert menu: the status line says
//   so. Mouse actions, file commands, rendering and the other dialogs are not recorded either. Switching to another tab
//   stops the recording.

extern HWND             hMainWindow ;
extern HWND             hStatusWindow ;
extern HMENU            hMainMenu ;
extern HINSTANCE        hInstance ;
extern CCodeMax         *Editor ;

Macro                    Macros [MACRO_SLOTS + 1] ;
std::string              MacroNames [MACRO_SLOTS + 1] ;
std::vector<std::string> MacroProblems ;
int                      MacroRepeatCount = 1 ;

static CScintilla        *RecordingEditor ;
static Macro             Recording ;
static bool              Playing ;
static bool              PendingCR ;            // the last step was the CR of a CR LF line end

static void SayRecording (void)
{
  PutStatusMessage (("Recording a macro: choose " + povwin::CommandPath (CM_RECORDMACRO) + " again to end it").c_str ()) ;
}

//------------------------------------------------------------------------------------------------------------------------
// recording

bool MacroIsRecording (void)
{
  return (RecordingEditor != NULL) ;
}

bool MacroIsPlaying (void)
{
  return (Playing) ;
}

static void Append (const MacroStep &s)
{
  PendingCR = false ;
  if (s.Kind == msText && !Recording.empty () && Recording.back ().Kind == msText && Recording.back ().Text.size () < 200)
  {
    Recording.back ().Text += s.Text ;              // typed words read as words in the file
    return ;
  }
  Recording.push_back (s) ;
}

static MacroStep Step (int Kind, int Command)
{
  MacroStep s ;

  s.Kind = Kind ;
  s.Command = Command ;
  s.Flags = 0 ;
  return (s) ;
}

void MacroStartRecording (CScintilla *e)
{
  if (e == NULL || Playing || RecordingEditor != NULL)
    return ;
  Recording.clear () ;
  PendingCR = false ;
  RecordingEditor = e ;
  e->Send (SCI_STARTRECORD) ;
  SayRecording () ;
  MacroUpdateMenu () ;
}

static void EndRecording (void)
{
  if (RecordingEditor == NULL)
    return ;
  RecordingEditor->Send (SCI_STOPRECORD) ;
  RecordingEditor = NULL ;
  PendingCR = false ;
  MacroUpdateMenu () ;
}

void MacroStopRecording (bool AskToSave)
{
  std::string str ;
  int         slot ;
  std::string name ;

  if (RecordingEditor == NULL)
    return ;
  EndRecording () ;
  if (Recording.empty ())
  {
    PutStatusMessage ("Macro recording stopped: nothing was recorded") ;
    return ;
  }
  Macros [MACRO_LAST] = Recording ;
  MacroNames [MACRO_LAST] = "" ;
  MacrosSave (MACRO_LAST) ;
  if (AskToSave && ShowSaveMacroDialog (&slot, &name))
  {
    Macros [slot] = Recording ;
    MacroNames [slot] = name ;
    if (MacrosSave (slot))
      str = "Macro saved as " + std::to_string (slot + 1) + " (" + std::to_string (Recording.size ()) + " steps)" ;
    else
      str = "Macro " + std::to_string (slot + 1) + " could not be written to pvedit-macros.ini" ;
  }
  else
    str = "Macro recorded (" + std::to_string (Recording.size ()) + " steps): " + povwin::CommandPath (CM_PLAYLASTMACRO) + " plays it" ;
  PutStatusMessage (str.c_str ()) ;
  MacroUpdateMenu () ;                              // the new name among the macros
}

void MacroToggleRecording (void)
{
  if (RecordingEditor != NULL)
    MacroStopRecording (true) ;
  else if (Editor != NULL)
    MacroStartRecording (Editor) ;
  else
    MessageBeep (MB_ICONEXCLAMATION) ;
}

void MacroEditorChanged (CScintilla *Current)
{
  if (RecordingEditor != NULL && RecordingEditor != Current)
  {
    MacroStopRecording (false) ;
    PutStatusMessage ("Macro recording stopped because the tab changed; kept as the last recording") ;
  }
}

void MacroEditorClosing (CScintilla *e)
{
  if (RecordingEditor == e)
    MacroStopRecording (false) ;
}

void MacroRecordNotify (CScintilla *e, const SCNotification *scn)
{
  if (e != RecordingEditor || HostActionDepth != 0 || Playing)
    return ;
  if (scn->message == SCI_REPLACESEL)
  {
    const char *text = (const char *) scn->lParam ;
    if (text == NULL || *text == '\0')
      return ;
    std::string s (text) ;
    if (s == "\r" || s == "\n")
    {
      if (s == "\n" && PendingCR)
      {
        PendingCR = false ;                         // the LF of a CR LF line end
        return ;
      }
      Append (Step (msSci, FindCommandBySci (SCI_NEWLINE))) ;
      PendingCR = s == "\r" ;
      return ;
    }
    MacroStep t = Step (msText, -1) ;
    t.Text = s ;
    Append (t) ;
    return ;
  }
  int command = FindCommandBySci ((int) scn->message) ;
  if (command >= 0)
    Append (Step (msSci, command)) ;
  // anything else (SCI_GOTOPOS, SCI_SETSELECTIONMODE, a message with a pointer) is not in the table: dropped
}

void MacroRecordCommand (int Command)
{
  if (RecordingEditor == NULL || Playing || HostActionDepth != 0 || Command < 0 || !EditCommands [Command].Macro)
    return ;
  Append (Step (msCmd, Command)) ;
}

void MacroRecordFind (bool Replace, bool All, bool Up, const std::string &What, const std::string &With, int Flags)
{
  if (RecordingEditor == NULL || Playing || What == "")
    return ;
  MacroStep s = Step (Replace ? msReplace : msFind, -1) ;
  s.Text = What ;
  s.With = With ;
  s.Flags = (Flags & (mfCase | mfWord | mfRegExp)) | (Up ? mfUp : 0) | (All ? mfAll : 0) ;
  Append (s) ;
}

void MacroNoteUndo (void)
{
  if (RecordingEditor != NULL)
    PutStatusMessage ("Undo and Redo are not recorded in a macro") ;
}

MacroCommandScope::MacroCommandScope (WORD Id)
{
  if (RecordingEditor != NULL && !Playing && HostActionDepth == 0)
  {
    if (Id == CM_UNDO || Id == CM_REDO)
      MacroNoteUndo () ;
    else if (Id >= CM_FIRSTINSERTMENUITEM && Id <= CM_LASTINSERTMENUITEM)
      PutStatusMessage ("What the Insert menu puts into the text is not recorded in a macro") ;      // (the caret stays in front of it)
    else if (FindCommandByPost (Id) >= 0)
      MacroRecordCommand (FindCommandByPost (Id)) ;
    else
    {
      // the menu item of a row that Scintilla or a local action runs (Edit > Cut, Edit > Lines > Duplicate Line or
      // Selection, Search > Find Previous ...): recorded as the row itself, as its key would be. (Indent and Unindent,
      // which show the keys of the rows Tab and BackTab, have rows of their own: they work on whole lines, and the keys do
      // not when the selection is inside a line.)
      int row = EditCmdMenuRow (Id) ;
      if (row >= 0 && EditCommands [row].Post == 0 && EditCommands [row].Sci != 0)
        Append (Step (msSci, row)) ;
      else if (row >= 0)
        MacroRecordCommand (row) ;
    }
  }
  HostActionDepth++ ;
}

MacroCommandScope::~MacroCommandScope ()
{
  HostActionDepth-- ;
  if (RecordingEditor != NULL && HostActionDepth == 0 && LOWORD (SendMessage (hStatusWindow, SB_GETTEXTLENGTH, 0, 0)) == 0)
    SayRecording () ;
}

//------------------------------------------------------------------------------------------------------------------------
// playback

static bool RunStep (CScintilla *e, const MacroStep &s)
{
  switch (s.Kind)
  {
    case msSci :
         e->Send (EditCommands [s.Command].Sci) ;
         return (true) ;

    case msText :
         e->Send (SCI_REPLACESEL, 0, (sptr_t) s.Text.c_str ()) ;
         return (true) ;

    case msCmd :
         {
           const EditCommand &c = EditCommands [s.Command] ;
           if (c.Post >= ID_FIRSTLOCAL)
             e->LocalKeyAction (c.Post) ;
           else if (c.Post != 0)
             HandleCommand (c.Post, 0) ;           // the same function the posted key or the menu item reaches
           else if (c.Sci != 0)
             e->Send (c.Sci) ;
         }
         return (true) ;

    case msFind :
         return (e->MacroFind (s.Text, s.Flags)) ; // false: nothing found, so the macro stops

    case msReplace :
         e->MacroReplace (s.Text, s.With, s.Flags) ;
         return (true) ;
  }
  return (false) ;
}

bool MacroChanges (const Macro &m)
{
  for (size_t i = 0 ; i < m.size () ; i++)
    if (m [i].Kind == msText || m [i].Kind == msReplace || (m [i].Kind != msFind && EditRowChanges (m [i].Command)))
      return (true) ;
  return (false) ;
}

bool MacroPlay (CScintilla *e, const Macro &m, int Times)
{
  bool        ok = true ;

  if (e == NULL || m.empty () || Playing)
    return (false) ;
  if (RecordingEditor != NULL)
  {
    PutStatusMessage ("A macro cannot be played while one is being recorded") ;
    MessageBeep (MB_ICONEXCLAMATION) ;
    return (false) ;
  }
  if (e->IsReadOnly () && MacroChanges (m))
  {
    EditSayReadOnly () ;
    return (false) ;
  }
  Playing = true ;
  {
    HostAction h ;
    e->Send (SCI_BEGINUNDOACTION) ;               // one Undo removes the whole playback, repeats included
    for (int t = 0 ; t < Times && ok ; t++)
      for (size_t i = 0 ; i < m.size () && ok ; i++)
        ok = RunStep (e, m [i]) ;
    e->Send (SCI_ENDUNDOACTION) ;
  }
  Playing = false ;
  return (ok) ;
}

bool MacroPlaySlot (int Slot)
{
  char        str [128] ;
  int         times = MacroRepeatCount ;

  MacroRepeatCount = 1 ;
  if (Slot < 0 || Slot > MACRO_LAST || Macros [Slot].empty () || Editor == NULL)
  {
    MessageBeep (MB_ICONEXCLAMATION) ;
    return (false) ;
  }
  bool ok = MacroPlay (Editor, Macros [Slot], times) ;
  if (ok)
  {
    sprintf (str, times > 1 ? "Macro played %d times" : "Macro played", times) ;
    PutStatusMessage (str) ;
  }
  else if (!Playing && RecordingEditor == NULL && !(Editor->IsReadOnly () && MacroChanges (Macros [Slot])))
    PutStatusMessage ("Macro stopped: a search in it found nothing") ;
  return (ok) ;
}

void MacroSetRepeatCount (void)
{
  char        str [96] ;

  int n = ShowEnterValueDialog ("Repeat Count", "Times", 1, 9999, MacroRepeatCount) ;
  if (n < 1)
    return ;
  MacroRepeatCount = n ;
  sprintf (str, "The next macro played runs %d time%s", n, n == 1 ? "" : "s") ;
  PutStatusMessage (str) ;
}

//------------------------------------------------------------------------------------------------------------------------
// steps as text

static std::string Quote (const std::string &s)
{
  std::string r = "\"" ;
  char        buf [8] ;

  for (size_t i = 0 ; i < s.size () ; i++)
  {
    unsigned char c = (unsigned char) s [i] ;
    switch (c)
    {
      case '\\' : r += "\\\\" ; break ;
      case '"' :  r += "\\\"" ; break ;
      case '\n' : r += "\\n" ;  break ;
      case '\t' : r += "\\t" ;  break ;
      default :
           if (c < 0x20 || c > 0x7e)
           {
             sprintf (buf, "\\x%02X", c) ;
             r += buf ;
           }
           else
             r += (char) c ;
    }
  }
  return (r + "\"") ;
}

static const char *SkipBlanks (const char *p)
{
  while (*p == ' ' || *p == '\t')
    p++ ;
  return (p) ;
}

static bool Unquote (const char *&p, std::string &Out)
{
  p = SkipBlanks (p) ;
  if (*p != '"')
    return (false) ;
  Out = "" ;
  for (p++ ; *p != '"' ; p++)
  {
    if (*p == '\0')
      return (false) ;
    if (*p != '\\')
    {
      Out += *p ;
      continue ;
    }
    switch (*++p)
    {
      case '\\' : Out += '\\' ; break ;
      case '"' :  Out += '"' ;  break ;
      case 'n' :  Out += '\n' ; break ;
      case 't' :  Out += '\t' ; break ;
      case 'x' :
           if (isxdigit ((unsigned char) p [1]) && isxdigit ((unsigned char) p [2]))
           {
             char hex [3] = { p [1], p [2], '\0' } ;
             Out += (char) strtoul (hex, NULL, 16) ;
             p += 2 ;
             break ;
           }
           return (false) ;
      default :
           return (false) ;
    }
  }
  p++ ;
  return (true) ;
}

static std::string Word (const char *&p)
{
  std::string w ;

  p = SkipBlanks (p) ;
  while (*p != '\0' && *p != ' ' && *p != '\t' && *p != '"')
    w += *p++ ;
  return (w) ;
}

static std::string FlagWords (int Flags, bool Replace)
{
  std::string s ;

  if (Flags & mfCase)
    s += " case" ;
  if (Flags & mfWord)
    s += " word" ;
  if (Flags & mfRegExp)
    s += " regexp" ;
  if (!Replace && (Flags & mfUp))
    s += " up" ;
  if (Replace && (Flags & mfAll))
    s += " all" ;
  return (s) ;
}

std::string MacroStepToString (const MacroStep &s)
{
  switch (s.Kind)
  {
    case msSci :     return (std::string ("Sci ") + EditCommands [s.Command].Name) ;
    case msCmd :     return (std::string ("Cmd ") + EditCommands [s.Command].Name) ;
    case msText :    return ("Text " + Quote (s.Text)) ;
    case msFind :    return ("Find " + Quote (s.Text) + FlagWords (s.Flags, false)) ;
    case msReplace : return ("Replace " + Quote (s.Text) + " " + Quote (s.With) + FlagWords (s.Flags, true)) ;
  }
  return ("") ;
}

bool MacroStepFromString (const char *Text, MacroStep *s, std::string *Problem)
{
  const char  *p = Text ;
  std::string kind = Word (p) ;

  s->Flags = 0 ;
  s->Command = -1 ;
  s->Text = s->With = "" ;
  if (_stricmp (kind.c_str (), "Sci") == 0 || _stricmp (kind.c_str (), "Cmd") == 0)
  {
    bool sci = _stricmp (kind.c_str (), "Sci") == 0 ;
    std::string name = Word (p) ;
    int command = FindCommandByName (name.c_str ()) ;
    if (command < 0)
    {
      *Problem = "unknown command '" + name + "'" ;
      return (false) ;
    }
    const EditCommand &c = EditCommands [command] ;
    if (sci ? (c.Sci == 0 || c.Post != 0) : !c.Macro)
    {
      *Problem = name + (sci ? " is not a Scintilla command" : " cannot be used in a macro") ;
      return (false) ;
    }
    s->Kind = sci ? msSci : msCmd ;
    s->Command = command ;
  }
  else if (_stricmp (kind.c_str (), "Text") == 0)
  {
    s->Kind = msText ;
    if (!Unquote (p, s->Text) || s->Text == "")
    {
      *Problem = "Text needs a quoted string" ;
      return (false) ;
    }
  }
  else if (_stricmp (kind.c_str (), "Find") == 0 || _stricmp (kind.c_str (), "Replace") == 0)
  {
    bool replace = _stricmp (kind.c_str (), "Replace") == 0 ;
    s->Kind = replace ? msReplace : msFind ;
    if (!Unquote (p, s->Text) || s->Text == "" || (replace && !Unquote (p, s->With)))
    {
      *Problem = kind + (replace ? " needs two quoted strings" : " needs a quoted string") ;
      return (false) ;
    }
    for (std::string w = Word (p) ; w != "" ; w = Word (p))
    {
      if (_stricmp (w.c_str (), "case") == 0)
        s->Flags |= mfCase ;
      else if (_stricmp (w.c_str (), "word") == 0)
        s->Flags |= mfWord ;
      else if (_stricmp (w.c_str (), "regexp") == 0)
        s->Flags |= mfRegExp ;
      else if (!replace && _stricmp (w.c_str (), "up") == 0)
        s->Flags |= mfUp ;
      else if (replace && _stricmp (w.c_str (), "all") == 0)
        s->Flags |= mfAll ;
      else
      {
        *Problem = "unknown option '" + w + "'" ;
        return (false) ;
      }
    }
  }
  else
  {
    *Problem = "unknown step '" + kind + "'" ;
    return (false) ;
  }
  if (*SkipBlanks (p) != '\0')
  {
    *Problem = "unexpected text after the step" ;
    return (false) ;
  }
  return (true) ;
}

//------------------------------------------------------------------------------------------------------------------------
// pvedit-macros.ini

static const char MacrosFileHeader [] =
  "; POV-Ray for Windows editor macros. Slots 1-10 are those of Tools > Macros; [Last] is the last recording.\r\n"
  "; Step forms (steps run in the order of the lines):\r\n"
  ";   Sci <Command>                        a Scintilla command (names as in pvedit-keys.ini)\r\n"
  ";   Text \"<text>\"                        typed text; escapes \\n \\t \\\" \\\\ and \\xNN\r\n"
  ";   Cmd <HostCommand>                    a POV-Ray editor command\r\n"
  ";   Find \"<text>\" [case] [word] [regexp] [up]\r\n"
  ";   Replace \"<text>\" \"<with>\" [case] [word] [regexp] [all]\r\n"
  "; Paste inserts the clipboard as it is when the macro is played. Undo and Redo are not recorded.\r\n"
  "; Edit this file in POV-Ray: it is reloaded when you save it.\r\n" ;

static const char *SectionName (int Slot, char *Buffer)
{
  if (Slot == MACRO_LAST)
    return ("Last") ;
  sprintf (Buffer, "Macro%d", Slot + 1) ;
  return (Buffer) ;
}

void MacrosLoad (void)
{
  std::string       file = MacrosFileName () ;
  std::vector<char> buf (262144) ;
  char              section [16] ;

  MacroProblems.clear () ;
  for (int slot = 0 ; slot <= MACRO_LAST ; slot++)
  {
    Macros [slot].clear () ;
    MacroNames [slot] = "" ;
    // the name comes from SectionName's result, not from the buffer, which [Last] never fills
    std::string sectionName = SectionName (slot, section) ;
    DWORD n = GetPrivateProfileSection (sectionName.c_str (), &buf [0], (DWORD) buf.size (), file.c_str ()) ;
    int line = 0 ;
    for (const char *p = &buf [0] ; p < &buf [0] + n && *p != '\0' ; p += strlen (p) + 1)
    {
      const char *eq = strchr (p, '=') ;
      if (*p == ';' || eq == NULL)
        continue ;
      std::string name (p, eq - p) ;
      if (_stricmp (name.c_str (), "Name") == 0)
      {
        // a hand-edited name is cut to the length the Save Macro dialog allows
        MacroNames [slot] = eq + 1 ;
        if (MacroNames [slot].size () > MACRO_NAME_MAX)
        {
          MacroNames [slot].resize (MACRO_NAME_MAX) ;
          MacroProblems.push_back ("pvedit-macros.ini [" + sectionName + "] Name: longer than " + std::to_string (MACRO_NAME_MAX) + " characters (shortened)") ;
        }
        continue ;
      }
      line++ ;
      MacroStep s ;
      std::string problem ;
      if (_strnicmp (name.c_str (), "Step", 4) == 0 && MacroStepFromString (eq + 1, &s, &problem))
        Macros [slot].push_back (s) ;
      else
      {
        if (problem == "")
          problem = "'" + name + "' is not Name or StepN" ;
        MacroProblems.push_back ("pvedit-macros.ini [" + sectionName + "] " + name + ": " + problem + " (skipped)") ;
      }
    }
  }
  MacroUpdateMenu () ;
}

bool MacrosSave (int Slot)
{
  std::string file = MacrosFileName () ;
  std::string lines ;
  char        section [16] ;
  char        key [32] ;

  if (Slot < 0 || Slot > MACRO_LAST)
    return (false) ;
  CreateDirectory ((LPCSTR) EditIniDir, NULL) ;
  if (GetFileAttributes (file.c_str ()) == INVALID_FILE_ATTRIBUTES)
  {
    HANDLE h = CreateFile (file.c_str (), GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL) ;
    if (h == INVALID_HANDLE_VALUE)
    {
      EditReportWriteFailure (file.c_str ()) ;
      return (false) ;
    }
    DWORD wrote ;
    WriteFile (h, MacrosFileHeader, (DWORD) strlen (MacrosFileHeader), &wrote, NULL) ;
    CloseHandle (h) ;
  }
  if (Macros [Slot].empty ())
  {
    if (SettingsWriteSection (SectionName (Slot, section), NULL, file.c_str ()) != 0)
      return (true) ;
    EditReportWriteFailure (file.c_str ()) ;
    return (false) ;
  }
  if (Slot != MACRO_LAST)
    lines += "Name=" + MacroNames [Slot] + std::string (1, '\0') ;
  for (size_t i = 0 ; i < Macros [Slot].size () ; i++)
  {
    sprintf (key, "Step%u=", (unsigned) i + 1) ;
    lines += key + MacroStepToString (Macros [Slot] [i]) + std::string (1, '\0') ;
  }
  lines += std::string (1, '\0') ;
  // one call replaces the whole section, so steps of a longer old macro do not linger
  if (SettingsWriteSection (SectionName (Slot, section), lines.c_str (), file.c_str ()) != 0)
    return (true) ;
  EditReportWriteFailure (file.c_str ()) ;          // said once per run (status bar and message window)
  return (false) ;
}

//------------------------------------------------------------------------------------------------------------------------
// menu

std::string MacroMenuText (int Slot)
{
  char        str [32] ;

  if (Slot < 9)
    sprintf (str, "&%d ", Slot + 1) ;
  else
    strcpy (str, "1&0 ") ;
  if (Macros [Slot].empty ())
    return (std::string (str) + "(empty)") ;
  if (MacroNames [Slot] == "")
    return (std::string (str) + "Macro " + std::to_string (Slot + 1)) ;
  std::string name ;
  for (size_t i = 0 ; i < MacroNames [Slot].size () && i < MACRO_NAME_MAX ; i++)
  {
    if (MacroNames [Slot] [i] == '&')
      name += '&' ;                                 // a literal '&' in a menu item
    name += MacroNames [Slot] [i] ;
  }
  return (std::string (str) + name) ;
}

// the saved macros in the menu Macros, and what of that menu can be chosen
void MacroUpdateMenu (void)
{
  bool        recording = RecordingEditor != NULL ;
  bool        canPlay = Editor != NULL && !recording ;
  std::vector<povwin::MenuListEntry> entries ;

  for (int i = 0 ; i < MACRO_SLOTS ; i++)
  {
    int id = CM_PLAYMACRO1 + i * (CM_PLAYMACRO2 - CM_PLAYMACRO1) ;
    UINT state = canPlay && !Macros [i].empty () && !(Editor->IsReadOnly () && MacroChanges (Macros [i])) ? MFS_ENABLED : MFS_GRAYED ;
    entries.push_back ({ povwin::TextWithKey (MacroMenuText (i), MenuKeyText (id)), id, NULL, 0, state }) ;
  }
  povwin::SetMenuList (hMainMenu, CM_LISTMACROS, entries) ;
  EnableMenuItem (CM_RECORDMACRO, Editor != NULL) ;
  CheckMenuItem (CM_RECORDMACRO, recording) ;
  EnableMenuItem (CM_PLAYLASTMACRO, canPlay && !Macros [MACRO_LAST].empty ()) ;
  EnableMenuItem (CM_SETREPEATCOUNT, Editor != NULL) ;
}

//------------------------------------------------------------------------------------------------------------------------
// Save Macro dialog (IDD_SAVEMACRO): a slot and a name; Discard keeps the recording only as [Last]

typedef struct
{
  int           Slot ;
  std::string   Name ;
} SaveMacroParams ;

static INT_PTR CALLBACK SaveMacroDlgProc (HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam)
{
  SaveMacroParams *p = (SaveMacroParams *) GetWindowLongPtr (hDlg, DWLP_USER) ;
  std::string     str ;
  char            name [MACRO_NAME_MAX + 1] ;

  switch (message)
  {
    case WM_INITDIALOG :
         SetWindowLongPtr (hDlg, DWLP_USER, lParam) ;
         p = (SaveMacroParams *) lParam ;
         for (int i = 0 ; i < MACRO_SLOTS ; i++)
         {
           // a std::string, not sprintf into char [128]: a name from the file can be of any length
           str = std::to_string (i + 1) + ": " + (Macros [i].empty () ? "(empty)" : MacroNames [i] == "" ? "(no name)" : MacroNames [i].substr (0, MACRO_NAME_MAX)) ;
           SendDlgItemMessage (hDlg, IDC_SAVEMACRO_SLOT, CB_ADDSTRING, 0, (LPARAM) str.c_str ()) ;
         }
         SendDlgItemMessage (hDlg, IDC_SAVEMACRO_SLOT, CB_SETCURSEL, p->Slot, 0) ;
         str = std::to_string (Recording.size ()) + " steps recorded. Discard keeps them only as the last recording." ;
         SetDlgItemText (hDlg, IDC_SAVEMACRO_STEPS, str.c_str ()) ;
         SendDlgItemMessage (hDlg, IDC_SAVEMACRO_NAME, EM_LIMITTEXT, MACRO_NAME_MAX, 0) ;
         SetDlgItemText (hDlg, IDC_SAVEMACRO_NAME, p->Name.c_str ()) ;
         return (TRUE) ;

    case WM_COMMAND :
         switch (LOWORD (wParam))
         {
           case IDOK :
                p->Slot = (int) SendDlgItemMessage (hDlg, IDC_SAVEMACRO_SLOT, CB_GETCURSEL, 0, 0) ;
                GetDlgItemText (hDlg, IDC_SAVEMACRO_NAME, name, sizeof (name)) ;
                p->Name = name ;
                if (p->Slot < 0 || p->Slot >= MACRO_SLOTS)
                {
                  MessageBeep (MB_ICONEXCLAMATION) ;
                  return (TRUE) ;
                }
                EndDialog (hDlg, IDOK) ;
                return (TRUE) ;

           case IDCANCEL :
                EndDialog (hDlg, IDCANCEL) ;
                return (TRUE) ;
         }
         break ;
  }
  return (FALSE) ;
}

bool ShowSaveMacroDialog (int *Slot, std::string *Name)
{
  SaveMacroParams p ;

  p.Slot = 0 ;
  for (int i = MACRO_SLOTS - 1 ; i >= 0 ; i--)      // the first empty slot, else slot 1
    if (Macros [i].empty ())
      p.Slot = i ;
  p.Name = "" ;
  if (DialogBoxParam (hInstance, MAKEINTRESOURCE (IDD_SAVEMACRO), hMainWindow, SaveMacroDlgProc, (LPARAM) &p) != IDOK)
    return (false) ;
  *Slot = p.Slot ;
  *Name = p.Name ;
  return (true) ;
}
