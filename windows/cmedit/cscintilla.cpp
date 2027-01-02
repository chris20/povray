//******************************************************************************
///
/// @file windows/cmedit/cscintilla.cpp
///
/// CScintilla: one text in the editor, in a window of the Scintilla control.
/// What does not depend on the control is at the end.
///
//******************************************************************************

#include "cmedit.h"
#include "cscintilla.h"
#include "settings.h"
#include "menusupport.h"
#include "eventhandlers.h"
#include "editorinterface.h"
#include "dialogs.h"
#include "..\pvcommands.h"
#include "..\pvedit.h"
#include "..\pvdpi.h"
#include "..\pvfilename.h"
#include "..\pvunderlaygui.h"
#include "ILexer.h"           // Scintilla::ILexer5, needed before Lexilla.h
#include "Lexilla.h"
#include "keymap.h"
#include "editcmds.h"
#include "msgpane.h"
#include "msgsettings.h"
#include "savefile.h"
#include "changedlines.h"

#include <string>
#include <vector>
#include <algorithm>

bool                    CScintilla::SaveDialogActive ;
static char             LanguageNames [] [32] = {"", "C/C++", "Basic", "Java", "Pascal", "SQL", "POV-Ray", "HTML", "XML", "INI"} ;

extern int              AutoReload ;
extern int              NotifyBase ;
extern bool             CreateBackups ;
extern bool             LastOverwrite ;
extern bool             UndoAfterSave ;
extern bool             MessagePaneVisible ;
extern HWND             hMainWindow ;
extern HWND             hTabWindow ;
extern HWND             hNotifyWindow ;
extern HINSTANCE        hInstance ;
extern CCodeMax         *Editor ;
extern CStdString       BinariesPath ;
extern CStdString       DocumentsPath;
extern CStdString       InitialDir ;
extern CStdString       IncludeFilename ;
extern CStdString       CommandLine ;
extern EditConfigStruct EditConfig ;

bool KeywordExpansion (CCodeMax *e, bool Reverse, bool OverlayCommand) ;   // editorinterface.cpp
void EditorPropertiesChanged (void) ;                                        // editorinterface.cpp

//------------------------------------------------------------------------------------------------------------------------
// keyword lists (filled once, by SetKeywords in editorinterface.cpp)

// the 29 words that the parser takes after '#' (Parse_Directive in source/parser/parser_tokenizer.cpp)
static const char *DirectiveWords [] =
{
  "break", "breakpoint", "case", "debug", "declare", "default", "else", "elseif", "end", "error", "fclose",
  "fopen", "for", "if", "ifdef", "ifndef", "include", "local", "macro", "range", "read", "render",
  "statistics", "switch", "undef", "version", "warning", "while", "write", NULL
} ;

static std::string      KeywordsDirectives ;    // LexPOV list 0 -> SCE_POV_DIRECTIVE / SCE_POV_BADDIRECTIVE
static std::string      KeywordsSDL ;           // LexPOV list 1 -> SCE_POV_WORD2
static std::string      KeywordsUser ;          // LexPOV list 5 -> SCE_POV_WORD6 (user-keywords.txt)
static std::string      KeywordsCompletion ;    // sorted, space-separated, for SCI_AUTOCSHOW
static CStdString       FindMRU ;               // '\n'-separated, newest first
static CStdString       ReplaceMRU ;
static std::string      FindWhat ;
static std::string      ReplaceWith ;

void CScintilla::SetKeywordLists (LPCSTR SDLKeywordList, LPCSTR INIKeywordList)
{
  std::vector<std::string> words ;
  bool                     user = true ;

  // SDLKeywordList: the words of user-keywords.txt, a line "#", then the reserved words (put together in pvedit.cpp)
  KeywordsDirectives = KeywordsSDL = KeywordsUser = "" ;
  for (const char **d = DirectiveWords ; *d != NULL ; d++)
    KeywordsDirectives += std::string (*d) + " " ;
  for (const char *s = SDLKeywordList ; s != NULL && *s != '\0' ; )
  {
    const char *e = strchr (s, '\n') ;
    std::string w (s, e != NULL ? e - s : strlen (s)) ;
    s = e != NULL ? e + 1 : s + w.length () ;
    if (w == "#")
      user = false ;
    else if (w != "")
    {
      (user ? KeywordsUser : KeywordsSDL) += w + " " ;
      if (w.length () > 1)                          // (a single letter needs no completion)
        words.push_back (w) ;
    }
  }
  std::sort (words.begin (), words.end ()) ;        // SCI_AUTOCSHOW wants a sorted list
  words.erase (std::unique (words.begin (), words.end ()), words.end ()) ;
  KeywordsCompletion = "" ;
  for (size_t i = 0 ; i < words.size () ; i++)
    KeywordsCompletion += (i ? " " : "") + words [i] ;
  // INIKeywordList is not used: Lexilla's "props" lexer has no keyword list (LexProps.cxx emptyWordListDesc),
  // so INI option names are no longer coloured as keywords
}

//------------------------------------------------------------------------------------------------------------------------
// key map: the run-time map ActiveKeys (keymap.cpp), in place of an earlier static KeyMap []. It drives the keys and
// what the menus show of them (KeysForCommand). Scintilla's default keymap is cleared first
// (SCI_CLEARALLCMDKEYS), so a key not in the map does nothing (Ctrl+L, Ctrl+T, Ctrl+D and the other Scintilla-only
// bindings are gone unless the user binds them; the Alt+Shift+arrow rectangular selection and the Ctrl + keypad zoom
// keys are back as defaults).
//   Post != 0 : the subclass consumes the key (TranslateKey): a WM_COMMAND id posted to hMainWindow, or an ID_* action
//               (keymap.h) that runs here
//   Sci != 0  : the key is given to Scintilla with SCI_ASSIGNCMDKEY (InstallKeyMap) and Scintilla runs that SCI_ command;
//               the two keys Scintilla cannot tell apart (Num0 and `, see SciKeyDirect) are run by TranslateKey instead
//   MenuCmd   : the CM_* id whose menu entry shows the key, besides Post; 0 = none

void CScintilla::InstallKeyMap (void)
{
  Call (SCI_CLEARALLCMDKEYS) ;                      // drop Scintilla's own defaults (scintilla/src/KeyMap.cxx)
  for (size_t i = 0 ; i < ActiveKeys.size () ; i++)
  {
    const KeyBinding &k = ActiveKeys [i] ;
    int sci = EditCommands [k.Command].Sci ;
    if (sci == 0 || EditCommands [k.Command].Post != 0 || !SciKeyDirect (k.Vk))
      continue ;
    int mods = ((k.Mods & HOTKEYF_SHIFT) ? SCMOD_SHIFT : 0) | ((k.Mods & HOTKEYF_CONTROL) ? SCMOD_CTRL : 0) | ((k.Mods & HOTKEYF_ALT) ? SCMOD_ALT : 0) ;
    Call (SCI_ASSIGNCMDKEY, SciKeyFromVk (k.Vk) + (mods << 16), sci) ;
  }
}

int CScintilla::KeyMapRows (int *Posted, int *Local, int *Assigned)
{
  *Posted = *Local = *Assigned = 0 ;
  for (size_t i = 0 ; i < ActiveKeys.size () ; i++)
  {
    const EditCommand &c = EditCommands [ActiveKeys [i].Command] ;
    if (c.Post == 0)
      (*Assigned)++ ;
    else if (c.Post >= ID_FIRSTLOCAL)
      (*Local)++ ;
    else
      (*Posted)++ ;
  }
  return ((int) ActiveKeys.size ()) ;
}

static bool IsRectangularCommand (int Sci)
{
  switch (Sci)
  {
    case SCI_LINEDOWNRECTEXTEND :
    case SCI_LINEUPRECTEXTEND :
    case SCI_CHARLEFTRECTEXTEND :
    case SCI_CHARRIGHTRECTEXTEND :
    case SCI_HOMERECTEXTEND :
    case SCI_VCHOMERECTEXTEND :
    case SCI_LINEENDRECTEXTEND :
    case SCI_PAGEUPRECTEXTEND :
    case SCI_PAGEDOWNRECTEXTEND :
         return (true) ;
  }
  return (false) ;
}

bool CScintilla::TranslateKey (CScintilla *e, UINT vk)
{
  BYTE        mods = 0 ;

  if (GetKeyState (VK_CONTROL) < 0)
    mods |= HOTKEYF_CONTROL ;
  if (GetKeyState (VK_SHIFT) < 0)
    mods |= HOTKEYF_SHIFT ;
  if (GetKeyState (VK_MENU) < 0)
    mods |= HOTKEYF_ALT ;
  int at = FindKey (ActiveKeys, mods, vk) ;
  if (at < 0 || FindSystemKey (mods, vk) >= 0)
    return (false) ;                                // Alt+F4, F10 ... always reach Windows
  int command = ActiveKeys [at].Command ;
  const EditCommand &c = EditCommands [command] ;
  if (e->IsReadOnly () && EditRowChanges (command))
  {
    EditSayReadOnly () ;
    return (true) ;
  }
  if (c.Post == 0 && !e->m_ColumnSel && IsRectangularCommand (c.Sci))
    return (true) ;                                 // "column selection" off: the Alt+Shift+arrow keys do nothing
  if (c.Post == 0)
  {
    if (c.Sci == SCI_UNDO || c.Sci == SCI_REDO)
      MacroNoteUndo () ;
    if (SciKeyDirect (vk))
      return (false) ;                              // Scintilla's own key map runs it
    e->Call (c.Sci) ;                               // recorded by Scintilla, as a key would be
    return (true) ;
  }
  if (c.Post >= ID_FIRSTLOCAL)
  {
    MacroRecordCommand (command) ;                  // once, by name, if it is on the whitelist
    HostAction h ;
    e->LocalKeyAction (c.Post) ;
  }
  else
    PostMessage (hMainWindow, WM_COMMAND, c.Post, 0) ;   // same route as CODEMAX_NOTIFY_REGISTEREDCMD; recorded by HandleCommand
  return (true) ;
}

// the CodeMax default keys that are not one Scintilla command (help 1.2.7.6.2)
void CScintilla::LocalKeyAction (WORD Action)
{
  switch (Action)
  {
    case ID_CODELIST :
         ShowCompletion () ;
         break ;

    case ID_FINDPREV :                              // Shift+F3
         if (FindWhat == "")
           Find () ;
         else
         {
           MacroRecordFind (false, false, true, FindWhat, "", MacroFlags ()) ;
           SearchNext (true) ;
         }
         break ;

    case ID_FINDNEXTWORD :                          // Ctrl+F3, Ctrl+Shift+F3: the selection (one line) or the word at the caret
    case ID_FINDPREVWORD :
         {
           Sci_Position start = Call (SCI_GETSELECTIONSTART) ;
           Sci_Position end = Call (SCI_GETSELECTIONEND) ;
           if (start == end || Call (SCI_LINEFROMPOSITION, start) != Call (SCI_LINEFROMPOSITION, end))
           {
             Sci_Position caret = Call (SCI_GETCURRENTPOS) ;
             start = Call (SCI_WORDSTARTPOSITION, caret, 1) ;
             end = Call (SCI_WORDENDPOSITION, caret, 1) ;
           }
           if (start == end)
           {
             MessageBeep (MB_ICONEXCLAMATION) ;
             break ;
           }
           std::string word (end - start + 1, '\0') ;
           Sci_TextRangeFull tr = { { start, end }, &word [0] } ;
           Call (SCI_GETTEXTRANGEFULL, 0, (sptr_t) &tr) ;
           word.resize (end - start) ;
           FindWhat = FromDocument (word) ;
           Call (SCI_SETSEL, start, end) ;            // search from the word itself, so the next one is found
           SearchNext (Action == ID_FINDPREVWORD) ;
         }
         break ;

    case ID_LINEOPENABOVE :                         // Ctrl+Shift+N: empty line above the caret line, caret on it
         {
           static const char *eols [] = { "\r\n", "\r", "\n" } ;
           const char *eol = eols [Call (SCI_GETEOLMODE) % 3] ;
           Sci_Position at = Call (SCI_POSITIONFROMLINE, Call (SCI_LINEFROMPOSITION, Call (SCI_GETCURRENTPOS))) ;
           Call (SCI_INSERTTEXT, at, (sptr_t) eol) ;
           Call (SCI_GOTOPOS, at) ;
         }
         break ;

    case ID_SELECTLINE :                            // Ctrl+Alt+F8: from the line text start to the line end
         Call (SCI_GOTOPOS, Call (SCI_GETLINEINDENTPOSITION, Call (SCI_LINEFROMPOSITION, Call (SCI_GETCURRENTPOS)))) ;
         Call (SCI_LINEENDEXTEND) ;
         break ;

    case ID_SCROLLLEFT :                            // Ctrl+PgUp / Ctrl+PgDn: scroll one character, caret stays
    case ID_SCROLLRIGHT :
         {
           int step = (int) Call (SCI_TEXTWIDTH, STYLE_DEFAULT, (sptr_t) " ") ;
           int x = (int) Call (SCI_GETXOFFSET) + (Action == ID_SCROLLLEFT ? -step : step) ;
           Call (SCI_SETXOFFSET, x < 0 ? 0 : x) ;
         }
         break ;

    case ID_SENTENCECUT :                           // Ctrl+Alt+K: cut the blank-line-delimited block round the caret
         Call (SCI_PARAUP) ;
         Call (SCI_PARADOWNEXTEND) ;
         Call (SCI_CUT) ;
         break ;

    case ID_RECORDMACRO :                           // posted, so the key's own WM_CHAR and key-up are past when it runs
         PostMessage (hMainWindow, WM_COMMAND, CM_RECORDMACRO, 0) ;
         break ;

    case ID_REPEATCOUNT :
         PostMessage (hMainWindow, WM_COMMAND, CM_SETREPEATCOUNT, 0) ;
         break ;

    case ID_KEYWORDEXPAND :                         // the Tab key's expansion as a command; Tab or Shift+Tab if none
    case ID_KEYWORDEXPANDBACK :
         if (!KeywordExpansion (this, Action == ID_KEYWORDEXPANDBACK, true))
           Call (Action == ID_KEYWORDEXPANDBACK ? SCI_BACKTAB : SCI_TAB) ;
         break ;
  }
}

//------------------------------------------------------------------------------------------------------------------------
// creation, subclass

void CScintilla::Initialise (HINSTANCE hInst)
{
  Scintilla_RegisterClasses (hInst) ;
}

CScintilla::CScintilla (HWND parent)
{
  RECT        rect ;

  m_Opened = false ;
  m_Language = tlNone ;
  m_Index = 0 ;
  m_BackedUp = false ;
  m_FileMissing = false ;
  m_TimeNotSaved.dwLowDateTime = m_TimeNotSaved.dwHighDateTime = 0 ;
  m_LButtonDown = false ;
  m_RMBDownX = m_RMBDownY = 0 ;
  m_RMBDownLine = m_RMBDownCol = -1 ;
  m_Tag.LongName [0] = '\0' ;
  m_Tag.ShortName [0] = '\0' ;
  m_LanguageName [0] = '\0' ;
  m_AutoIndent = taiPrevLine ;
  m_FontSizeCenti = 0 ;                             // no font until SetFontSpec (an empty face leaves Scintilla's own)
  m_FontWeight = FW_NORMAL ;
  m_FontItalic = false ;
  m_Dpi = 96 ;
  m_UndoLimit = -1 ;
  m_ColourSyntax = true ;
  m_LeftMargin = true ;
  m_OvertypeCaret = true ;
  m_ColumnSel = true ;
  m_SelBounds = false ;
  m_CaseSensitive = m_PreserveCase = m_WholeWord = m_RegExp = false ;
  m_SmoothScrolling = m_LineToolTips = false ;
  m_HSplitter = m_VSplitter = false ;
  m_SwallowChar = false ;
  m_ReplaceMode = false ;
  memset (&m_Display, 0, sizeof (m_Display)) ;      // everything off until SetupEditor gives the [Display] settings
  m_ErrorTextStyle = STYLE_DEFAULT ;
  m_LineDigits = 0 ;
  m_BraceA = m_BraceB = -1 ;
  m_BraceBad = false ;
  m_Occurrences = 0 ;
  m_SearchInvalid = false ;
  memset (&m_Colours, 0xff, sizeof (m_Colours)) ;   // CLR_INVALID everywhere until SetColors
  memset (&m_FontStyles, 0, sizeof (m_FontStyles)) ;

  GetClientRect (parent, &rect) ;
  TabCtrl_AdjustRect (parent, FALSE, &rect) ;
  m_hWnd = CreateWindowEx (0,
                           "Scintilla",
                           "",
                           WS_CHILD | WS_CLIPCHILDREN | WS_CLIPSIBLINGS,
                           rect.left,
                           rect.top,
                           rect.right - rect.left + 1,
                           rect.bottom - rect.top + 1,
                           parent,
                           (HMENU) this,
                           hInstance,
                           NULL) ;
  m_Fn = (SciFnDirect) SendMessage (m_hWnd, SCI_GETDIRECTFUNCTION, 0, 0) ;
  m_Ptr = (sptr_t) SendMessage (m_hWnd, SCI_GETDIRECTPOINTER, 0, 0) ;

  Call (SCI_SETCODEPAGE, DocumentCodePage (NULL)) ;  // the system code page (see DocumentCodePage)
  Call (SCI_STYLESETCHARACTERSET, STYLE_DEFAULT, SystemCharacterSet ()) ;   // again in ApplyStyles
  Call (SCI_SETMODEVENTMASK, 0) ;                   // no SCN_MODIFIED: cmedit uses none, and each one reached the main window
  InstallKeyMap () ;                                // Scintilla's default keys out, those of the table in keymap.cpp in
  Call (SCI_USEPOPUP, SC_POPUP_NEVER) ;             // cmedit shows its own context menu (WndProc)
  Call (SCI_SETEOLMODE, SC_EOL_CRLF) ;
  Call (SCI_SETMARGINTYPEN, 0, SC_MARGIN_NUMBER) ;
  Call (SCI_SETMARGINWIDTHN, 0, 0) ;                // the line numbers: display.cpp switches them on
  Call (SCI_SETMARGINTYPEN, 1, SC_MARGIN_COLOUR) ;  // a symbol margin painted with SCI_SETMARGINBACKN (LeftMarginBackground)
  Call (SCI_SETMARGINMASKN, 1, 1 << MarkerBookmark) ;
  Call (SCI_MARKERDEFINE, MarkerBookmark, SC_MARK_BOOKMARK) ;
  Call (SCI_MARKERDEFINE, MarkerErrorLine, SC_MARK_BACKGROUND) ;
  Call (SCI_AUTOCSETCHOOSESINGLE, 1) ;              // the only keyword that fits is put in without a list
  Call (SCI_AUTOCSETIGNORECASE, 0) ;                // POV-Ray keywords are case-sensitive
  m_OldWndProc = (WNDPROC) SetWindowLongPtrW (m_hWnd, GWLP_WNDPROC, (LONG_PTR) StaticWndProc) ;
  m_Dpi = DpiForWindowOrSystem (m_hWnd) ;           // the host's pixel constants follow it (SetMarginDpi)
  InitDisplay () ;                                  // margins, markers, indicator (display.cpp)
  povwin::UnderlayPaneOpened (m_hWnd, povwin::upkEditor) ;   // the render under the text, when it is chosen
}

// the render shown under the text (windows\pvunderlaygui.cpp) is shown only under the files of the render that made
// it: it is told which file this window holds, and when that file's text changes
void CScintilla::UnderlayFileNamed (void)
{
  povwin::UnderlayPaneFile (m_hWnd, m_Tag.LongName) ;
}

void CScintilla::UnderlayTextChanged (void)
{
  povwin::UnderlayPaneTextChanged (m_hWnd) ;
}

// A picture that stands beside the text is stronger where the text ends: that place is measured again a while after
// anything that can move it (UnderlayTextEdge, display.cpp)
void CScintilla::UnderlayTextMoved (void)
{
  povwin::UnderlayPaneTextMoved (m_hWnd) ;
}

// what is asked of an editor whose window has gone: answered with 0, as a message to such a window is
static sptr_t NoWindow (sptr_t, unsigned int message, uptr_t, sptr_t)
{
  switch (message)
  {
    // but there is no next one of these: a loop over all of them would never end with a 0
    case SCI_MARKERNEXT :
    case SCI_MARKERPREVIOUS :
    case SCI_SEARCHINTARGET :
    case SCI_FINDTEXTFULL :
    case SCI_GETFOLDPARENT :
         return (-1) ;
  }
  return (0) ;
}

CScintilla::~CScintilla ()
{
  MacroEditorClosing (this) ;
  povwin::UnderlayPaneClosing (m_hWnd) ;
  if (m_hWnd)
    DestroyWindow (m_hWnd) ;
}

LRESULT CScintilla::WndProc (UINT message, WPARAM wParam, LPARAM lParam)
{
  POINT                 point ;
  CodemaxPos            pos ;

  if (message == WM_KEYDOWN || message == WM_SYSKEYDOWN)
  {
    EditNoticeKeyPressed () ;                       // a kept start-up notice has been seen by now
    m_SwallowChar = false ;
    if (TypedWithAltGr ((UINT) wParam))
    {
      // its character comes next. Scintilla does not get the key: what it has for Ctrl+Alt and this key would act as well
      UpdateVirtualSpace () ;
      return (0) ;
    }
    if (message == WM_KEYDOWN && wParam == VK_TAB && EditConfig.TabKeywordExpansion && !IsReadOnly () && Call (SCI_AUTOCACTIVE) == 0 &&
        GetKeyState (VK_CONTROL) >= 0 && GetKeyState (VK_MENU) >= 0 && TabExpansion (GetKeyState (VK_SHIFT) < 0))
      m_SwallowChar = true ;
    else if (TranslateKey (this, (UINT) wParam))
      m_SwallowChar = true ;
    if (m_SwallowChar)
      return (0) ;
    UpdateVirtualSpace () ;
  }
  if ((message == WM_CHAR || message == WM_SYSCHAR) && m_SwallowChar)
  {
    // the WM_CHAR that TranslateMessage made from a key that has been used up
    m_SwallowChar = false ;
    return (0) ;
  }
  if (message == WM_LBUTTONDOWN)
    UpdateVirtualSpace () ;                         // whether a click can put the caret past the end of a line
  if (message == WM_RBUTTONDOWN)
  {
    m_RMBDownX = LOWORD (lParam) ;
    m_RMBDownY = HIWORD (lParam) ;
    if (GetSelFromPoint (m_RMBDownX, m_RMBDownY, &pos) == CODEMAX_SUCCESS)
    {
      m_RMBDownLine = pos.Line + 1 ;
      m_RMBDownCol = pos.Col + 1 ;
    }
    else
      m_RMBDownLine = m_RMBDownCol = -1 ;
    // don't pass it on (so the caret doesn't move)
    return (0) ;
  }
  if (message == WM_CONTEXTMENU)
  {
    if (Editor != this)
      return (0) ;
    // the commands that follow the focus (Copy, Select All ...) are to act on the text
    SetFocus (m_hWnd) ;
    GetCursorPos (&point) ;
    if (lParam == -1)
    {
      // from the keyboard (Shift+F10 or the menu key): for what stands at the caret, and shown there
      sptr_t at = Call (SCI_GETCURRENTPOS) ;
      Call (SCI_SCROLLCARET) ;
      point.x = (LONG) Call (SCI_POINTXFROMPOSITION, 0, at) ;
      point.y = (LONG) (Call (SCI_POINTYFROMPOSITION, 0, at) + Call (SCI_TEXTHEIGHT, 0)) ;
      ClientToScreen (m_hWnd, &point) ;
      m_RMBDownLine = GetLineNo () ;
      m_RMBDownCol = GetColNo () ;
    }
    int id = povwin::TrackClickMenu (ClickMenu (m_RMBDownLine, m_RMBDownCol), point, hMainWindow) ;
    m_RMBDownLine = m_RMBDownCol = -1 ;
    if (id == CM_OPENFILEUNDERCURSOR)
      OpenFileUnderCursorClick (id, 0) ;            // the file or the command line at the place that was clicked
    else if (id != 0)
      PostMessage (hMainWindow, WM_COMMAND, id, 0) ;
    return (0) ;
  }
  if (message == WM_CHAR && MessagePaneVisible && wParam == 0x1b)
  {
    MessagePaneVisible = false ;
    ShowMessagePane () ;
    return (0) ;
  }
  if (message == WM_PAINT || message == WM_PRINTCLIENT)
  {
    // the render shown under the text measures the rows it holds back (the caret's line, the selections) before
    // Scintilla paints, and adds the rows that changed to what is painted (windows\pvunderlaygui.cpp)
    povwin::UnderlayPanePaint (m_hWnd) ;
  }
  if (message == WM_CHAR && wParam < 0x20)
  {
    // the control character of a Ctrl+key that has no binding (Ctrl+B, Ctrl+L, ...): Scintilla would insert it as
    // text, because its key-down was not used up. Tab, Enter and Escape are bound
    // keys, so their WM_CHAR is ignored by Scintilla anyway
    return (0) ;
  }
  if (message == WM_NCDESTROY)
  {
    // Scintilla ends with its window, and that can go without this object: with the main window, when the program is told
    // to end while a message box is open
    m_Fn = NoWindow ;
    m_Ptr = 0 ;
  }
  return (CallWindowProcW (m_OldWndProc, m_hWnd, message, wParam, lParam)) ;
}

LRESULT CALLBACK CScintilla::StaticWndProc (HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
  try
  {
    CScintilla *e = (CScintilla *) GetWindowLongPtr (hWnd, GWLP_ID) ;
    if (e == NULL || hWnd != e->m_hWnd)
      return DefWindowProcW (hWnd, message, wParam, lParam) ;
    return (e->WndProc (message, wParam, lParam)) ;
  }
  catch (...)
  {
    ShowMessage ("ERROR: The editor code threw an exception handling message. Please report this as a bug.") ;
    return DefWindowProcW (hWnd, message, wParam, lParam) ;
  }
}

bool CScintilla::HandleNotify (const SCNotification *scn, LRESULT *result)
{
  switch (scn->nmhdr.code)
  {
    case SCN_CHARADDED :
         {
           HostAction h ;                           // not recorded: playback's NewLine indents again
           AutoIndentChar (scn->ch) ;
         }
         return (true) ;
  }
  return (false) ;
}

// the Tab key's keyword expansion: recorded once as KeywordExpand(Back), not as the text it inserts
bool CScintilla::TabExpansion (bool Reverse)
{
  bool        done ;

  {
    HostAction h ;
    done = KeywordExpansion (this, Reverse, true) ;
  }
  if (done)
    MacroRecordCommand (FindCommandByPost (Reverse ? ID_KEYWORDEXPANDBACK : ID_KEYWORDEXPAND)) ;
  return (done) ;
}

//------------------------------------------------------------------------------------------------------------------------
// positions: line and column (both from 0 on; a column is a byte in the line) <-> Scintilla's byte position and virtual space

Sci_Position CScintilla::PosFromLineCol (int Line0, int Col0, Sci_Position *Virtual) const
{
  Sci_Position lines = Call (SCI_GETLINECOUNT) ;

  if (Line0 >= lines)
    Line0 = (int) lines - 1 ;
  if (Line0 < 0)
    Line0 = 0 ;
  Sci_Position start = Call (SCI_POSITIONFROMLINE, Line0) ;
  Sci_Position end = Call (SCI_GETLINEENDPOSITION, Line0) ;
  Sci_Position pos = start + (Col0 < 0 ? 0 : Col0) ;
  if (pos > start && pos < end)
    pos = Call (SCI_POSITIONAFTER, pos - 1) ;       // a column inside a character of several bytes: its end
  if (Virtual != NULL)
    *Virtual = pos > end ? pos - end : 0 ;
  return (pos > end ? end : pos) ;
}

void CScintilla::LineColFromPos (Sci_Position Pos, Sci_Position Virtual, CodemaxPos &p) const
{
  Sci_Position line = Call (SCI_LINEFROMPOSITION, Pos) ;

  p.Line = (int) line ;
  p.Col = (int) (Pos - Call (SCI_POSITIONFROMLINE, line) + Virtual) ;
}

LRESULT CScintilla::GetSel (CodemaxRange *pRange, BOOL bNormalized)
{
  Sci_Position anchor = Call (SCI_GETANCHOR) ;
  Sci_Position caret = Call (SCI_GETCURRENTPOS) ;
  Sci_Position anchorVirtual = Call (SCI_GETSELECTIONNANCHORVIRTUALSPACE, 0) ;
  Sci_Position caretVirtual = Call (SCI_GETSELECTIONNCARETVIRTUALSPACE, 0) ;

  LineColFromPos (anchor, anchorVirtual, pRange->Start) ;
  LineColFromPos (caret, caretVirtual, pRange->End) ;
  if (bNormalized && (anchor > caret || (anchor == caret && anchorVirtual > caretVirtual)))
    std::swap (pRange->Start, pRange->End) ;
  pRange->ColumnSel = Call (SCI_SELECTIONISRECTANGLE) != 0 ;
  return (CODEMAX_SUCCESS) ;
}

LRESULT CScintilla::SetSel (const CodemaxRange *pRange, BOOL bMakeVisible)
{
  Sci_Position anchorVirtual ;
  Sci_Position caretVirtual ;
  Sci_Position anchor = PosFromLineCol (pRange->Start.Line, pRange->Start.Col, &anchorVirtual) ;
  Sci_Position caret = PosFromLineCol (pRange->End.Line, pRange->End.Col, &caretVirtual) ;

  if (bMakeVisible)
    ShowLines (anchor, caret) ;                     // a folded block opens (the parse-error jump comes here)
  Call (SCI_SETSELECTION, caret, anchor) ;
  if (anchorVirtual != 0 || caretVirtual != 0)
  {
    Call (SCI_SETSELECTIONNANCHORVIRTUALSPACE, 0, anchorVirtual) ;
    Call (SCI_SETSELECTIONNCARETVIRTUALSPACE, 0, caretVirtual) ;
  }
  if (bMakeVisible)
    Call (SCI_SCROLLCARET) ;
  return (CODEMAX_SUCCESS) ;
}

void CScintilla::SetCaretPos (int Line, int Col)
{
  CodemaxRange          range ;

  range.Start.Line = range.End.Line = Line - 1 ;
  range.Start.Col = range.End.Col = Col - 1 ;
  range.ColumnSel = FALSE ;
  SetSel (&range, TRUE) ;
}

LRESULT CScintilla::GetSelFromPoint (int xClient, int yClient, CodemaxPos *pPos)
{
  int margins = 0 ;
  int count = (int) Call (SCI_GETMARGINS) ;

  for (int i = 0 ; i < count ; i++)
    margins += (int) Call (SCI_GETMARGINWIDTHN, i) ;
  if (xClient < margins)
    return (0) ;                                    // beside the text
  LineColFromPos (Call (SCI_POSITIONFROMPOINT, xClient, yClient), 0, *pPos) ;
  return (CODEMAX_SUCCESS) ;
}

void CScintilla::UpdateVirtualSpace (void)
{
  // the caret may be past the end of a line if CursorBeyondEOL is on and it is not kept in the text (SelBounds)
  bool beyond = !m_SelBounds && CursorBeyondEOL ;
  // a rectangular selection may reach past the line ends while "column selection" is on
  Call (SCI_SETVIRTUALSPACEOPTIONS, (beyond ? SCVS_USERACCESSIBLE : SCVS_NONE) | (m_ColumnSel ? SCVS_RECTANGULARSELECTION : 0)) ;
}

//------------------------------------------------------------------------------------------------------------------------
// text

int CScintilla::GetLineLength (int line)
{
  if (line < 1 || line > Call (SCI_GETLINECOUNT))
    return (-1) ;
  return ((int) (Call (SCI_GETLINEENDPOSITION, line - 1) - Call (SCI_POSITIONFROMLINE, line - 1))) ;
}

CStdString CScintilla::GetLine (int nLine)
{
  int         len = GetLineLength (nLine) ;

  if (len < 0)
    return ("(error getting line)") ;
  std::string buffer (len + 1, '\0') ;
  Sci_Position start = Call (SCI_POSITIONFROMLINE, nLine - 1) ;
  Sci_TextRangeFull tr = { { start, start + len }, &buffer [0] } ;
  Call (SCI_GETTEXTRANGEFULL, 0, (sptr_t) &tr) ;
  return (CStdString (buffer.c_str ())) ;
}

CStdString CScintilla::GetCurrentWord (void)
{
  Sci_Position caret = Call (SCI_GETCURRENTPOS) ;
  Sci_Position start = Call (SCI_WORDSTARTPOSITION, caret, 1) ;
  Sci_Position end = Call (SCI_WORDENDPOSITION, caret, 1) ;
  std::string buffer (end - start + 1, '\0') ;
  Sci_TextRangeFull tr = { { start, end }, &buffer [0] } ;
  Call (SCI_GETTEXTRANGEFULL, 0, (sptr_t) &tr) ;
  return (CStdString (buffer.c_str ())) ;
}

LRESULT CScintilla::ReplaceText (LPCTSTR pszText, const CodemaxRange *pRange)
{
  if (pRange != NULL)
    Call (SCI_SETSEL, PosFromLineCol (pRange->Start.Line, pRange->Start.Col), PosFromLineCol (pRange->End.Line, pRange->End.Col)) ;
  Call (SCI_REPLACESEL, 0, (sptr_t) pszText) ;     // the caret ends up behind the new text
  return (CODEMAX_SUCCESS) ;
}

void CScintilla::ShowCompletion (void)
{
  Sci_Position caret = Call (SCI_GETCURRENTPOS) ;
  Sci_Position typed = caret - Call (SCI_WORDSTARTPOSITION, caret, 1) ;

  if (m_Display.CompleteIdentifiers && m_Language == tlPOVRay)
  {
    // the identifiers this file declares, merged into the keyword list (the Tab expansion stays keywords only)
    std::string list = DeclaredIdentifiers () ;
    if (list != "")
    {
      Call (SCI_AUTOCSHOW, typed, (sptr_t) list.c_str ()) ;
      return ;
    }
  }
  if (KeywordsCompletion != "")
    Call (SCI_AUTOCSHOW, typed, (sptr_t) KeywordsCompletion.c_str ()) ;
}

// the names this file declares (#declare, #local, #macro; the '#' must be a directive to the lexer, so commented
// out declarations do not count), merged with the keyword list; sorted and space-separated, as SCI_AUTOCSHOW wants it
std::string CScintilla::DeclaredIdentifiers (void)
{
  static const char        *directives [] = { "declare", "local", "macro", NULL } ;
  std::vector<std::string> words ;
  std::vector<Sci_Position> at ;
  Sci_Position             length = Call (SCI_GETLENGTH) ;
  const char               *text = (const char *) Call (SCI_GETCHARACTERPOINTER) ;

  for (Sci_Position p = 0 ; p < length && words.size () < 5000 ; p++)
  {
    if (text [p] != '#')
      continue ;
    for (const char **d = directives ; *d != NULL ; d++)
    {
      size_t n = strlen (*d) ;
      Sci_Position q = p + 1 + (Sci_Position) n ;
      if (q >= length || strncmp (text + p + 1, *d, n) != 0 || isalnum ((unsigned char) text [q]) || text [q] == '_')
        continue ;
      while (q < length && (text [q] == ' ' || text [q] == '\t'))
        q++ ;
      Sci_Position s = q ;
      if (q < length && (isalpha ((unsigned char) text [q]) || text [q] == '_'))
        while (q < length && (isalnum ((unsigned char) text [q]) || text [q] == '_'))
          q++ ;
      if (q - s > 1)                                // as the keyword list, one-letter names are left out
      {
        words.push_back (std::string (text + s, q - s)) ;
        at.push_back (p) ;
      }
      break ;
    }
  }
  if (m_ColourSyntax && !at.empty ())
  {
    if (Call (SCI_GETENDSTYLED) <= at.back ())
      Call (SCI_COLOURISE, Call (SCI_GETENDSTYLED), at.back () + 1) ;
    size_t kept = 0 ;
    for (size_t i = 0 ; i < words.size () ; i++)
      if (Call (SCI_GETSTYLEAT, at [i]) == SCE_POV_DIRECTIVE)
        words [kept++] = words [i] ;
    words.resize (kept) ;
  }
  if (words.empty ())
    return ("") ;
  for (size_t s = 0, e ; s < KeywordsCompletion.size () ; s = e + 1)
  {
    e = KeywordsCompletion.find (' ', s) ;
    if (e == std::string::npos)
      e = KeywordsCompletion.size () ;
    if (e > s)
      words.push_back (KeywordsCompletion.substr (s, e - s)) ;
  }
  std::sort (words.begin (), words.end ()) ;
  words.erase (std::unique (words.begin (), words.end ()), words.end ()) ;
  std::string list ;
  for (size_t i = 0 ; i < words.size () ; i++)
    list += (i ? " " : "") + words [i] ;
  return (list) ;
}

//------------------------------------------------------------------------------------------------------------------------
// files

static bool ReadWholeFile (LPCTSTR FileName, std::string &Text)
{
  HANDLE      h = CreateFile (FileName, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL) ;
  LARGE_INTEGER size ;
  DWORD       got = 0 ;
  bool        ok ;

  if (h == INVALID_HANDLE_VALUE)
    return (false) ;                                // (the caller asks GetLastError () why)
  ok = GetFileSizeEx (h, &size) != 0 ;
  if (ok && size.QuadPart >= 0x7fffffff)            // a document of Scintilla has less than 2 GB
  {
    SetLastError (ERROR_FILE_TOO_LARGE) ;
    ok = false ;
  }
  if (ok)
  {
    try
    {
      Text.resize ((size_t) size.QuadPart) ;
    }
    catch (const std::bad_alloc &)
    {
      SetLastError (ERROR_NOT_ENOUGH_MEMORY) ;
      ok = false ;
    }
  }
  if (ok)
    ok = Text.empty () || (ReadFile (h, &Text [0], (DWORD) Text.size (), &got, NULL) && got == Text.size ()) ;
  DWORD err = GetLastError () ;
  CloseHandle (h) ;
  SetLastError (err) ;
  return (ok) ;
}

static int GuessEolMode (const std::string &Text)
{
  size_t      n = Text.find_first_of ("\r\n") ;

  if (n == std::string::npos)
    return (SC_EOL_CRLF) ;
  if (Text [n] == '\n')
    return (SC_EOL_LF) ;
  return (n + 1 < Text.size () && Text [n + 1] == '\n' ? SC_EOL_CRLF : SC_EOL_CR) ;
}

//------------------------------------------------------------------------------------------------------------------------
// encoding. The file's bytes are kept as they are (load and save are byte-exact); what has to be chosen is how Scintilla
// turns typed, pasted and IME text into bytes, and how it draws bytes. POV-Ray's parser reads bytes: ASCII by default,
// "charset sys" = the system ANSI code page, "charset utf8", and a file whose first bytes are above 127 (a UTF-8 BOM)
// switches it to UTF-8. So:
//   - a file starting with a UTF-8 BOM is edited as UTF-8 (SC_CP_UTF8);
//   - otherwise the document is in the system code page: on a DBCS system (932, 936, 949, 950, 1361) or with the
//     "UTF-8 for worldwide language support" setting (65001) Scintilla is told that code page; on every single-byte
//     system it stays at code page 0 and the styles get the character set of the system code page. (Scintilla
//     converts input through the default style's character set, and DEFAULT_CHARSET or ANSI_CHARSET mean 1252 to it
//     on every locale.)
// GetSystemCodePage is GetACP; a test can replace it to try the other locales on a 1252 system.

UINT (WINAPI *CScintilla::GetSystemCodePage) (void) = GetACP ;

int CScintilla::DocumentCodePage (const std::string *Text)
{
  if (Text != NULL && Text->size () >= 3 && memcmp (Text->data (), "\xEF\xBB\xBF", 3) == 0)
    return (SC_CP_UTF8) ;
  UINT acp = GetSystemCodePage () ;
  switch (acp)
  {
    case 932 :                                      // Shift-JIS
    case 936 :                                      // GBK
    case 949 :                                      // Korean
    case 950 :                                      // Big5
    case 1361 :                                     // Johab
    case CP_UTF8 :
         return ((int) acp) ;
  }
  return (0) ;
}

int CScintilla::SystemCharacterSet (void)
{
  CHARSETINFO csi ;

  if (GetSystemCodePage () == CP_UTF8)
    return (DEFAULT_CHARSET) ;                      // Windows answers 254 for 65001, which is no GDI font character set
  if (TranslateCharsetInfo ((DWORD *) (UINT_PTR) GetSystemCodePage (), &csi, TCI_SRCCODEPAGE))
    return ((int) csi.ciCharset) ;
  return (DEFAULT_CHARSET) ;
}

static std::string Recode (const std::string &Text, UINT From, UINT To)
{
  if (Text.empty () || From == To)
    return (Text) ;
  int wlen = MultiByteToWideChar (From, 0, Text.data (), (int) Text.size (), NULL, 0) ;
  std::wstring w (wlen, L'\0') ;
  MultiByteToWideChar (From, 0, Text.data (), (int) Text.size (), &w [0], wlen) ;
  int len = WideCharToMultiByte (To, 0, w.data (), wlen, NULL, 0, NULL, NULL) ;
  std::string result (len, '\0') ;
  WideCharToMultiByte (To, 0, w.data (), wlen, &result [0], len, NULL, NULL) ;
  return (result) ;
}

// the find dialog and the rest of cmedit are ANSI (system code page); a UTF-8 document needs its search text in UTF-8
std::string CScintilla::ToDocument (const std::string &Ansi)
{
  if (Call (SCI_GETCODEPAGE) != SC_CP_UTF8)
    return (Ansi) ;
  return (Recode (Ansi, GetSystemCodePage (), CP_UTF8)) ;
}

std::string CScintilla::FromDocument (const std::string &Text)
{
  if (Call (SCI_GETCODEPAGE) != SC_CP_UTF8)
    return (Text) ;
  return (Recode (Text, CP_UTF8, GetSystemCodePage ())) ;
}

LRESULT CScintilla::OpenFile (LPCTSTR File)
{
  std::string text ;

  if (!ReadWholeFile (File, text) || !LoadText (text))
    return (0) ;
  return (CODEMAX_SUCCESS) ;
}

// The file's text again, after another program has changed it; false if it cannot be read, and the text stays. The file's
// time is taken first, so that a change made while it is read is noticed later. The caret, the first line shown and the
// bookmarks stay at their text, also if there are more or fewer lines in front of it now. (In a very long text, which would take
// long to compare, they stay on the lines with the same numbers.)
bool CScintilla::ReloadFile (void)
{
  const Sci_Position    longest = 32 << 20 ;
  auto                  text = [this] ()
  {
    return (std::string ((const char *) Call (SCI_GETCHARACTERPOINTER), (size_t) Call (SCI_GETLENGTH))) ;
  } ;
  const bool            compare = Call (SCI_GETLENGTH) <= longest ;
  const std::string     before = compare ? text () : "" ;
  std::vector<int>      bookmarks ;
  std::vector<TLineNow> lines ;
  std::string           marks ;
  int                   line = GetLineNo () ;
  int                   col = GetColNo () ;
  int                   top = GetTopLine () ;
  const int             below = line - top ;        // how far the caret is below the first line that is shown
  const bool            shown = below >= 0 && below < Call (SCI_LINESONSCREEN) ;
  FILETIME              time ;
  // where a line is now, counted from 1
  auto                  now = [&lines] (int Line) { return (Line <= (int) lines.size () ? lines [Line - 1].Line + 1 : Line) ; } ;

  for (sptr_t l = -1 ; (l = Call (SCI_MARKERNEXT, l + 1, 1 << MarkerBookmark)) >= 0 ; )
    bookmarks.push_back ((int) l + 1) ;
  GetFileTimeFromDisk (m_Tag.LongName, time) ;
  if (OpenFile (m_Tag.LongName) != CODEMAX_SUCCESS)
    return (false) ;
  m_Tag.TimeSaved = time ;
  if (compare && Call (SCI_GETLENGTH) <= longest)
    lines = LinesNow (before, text ()) ;
  for (int l : bookmarks)
    if (l > (int) lines.size () || !lines [l - 1].Gone)
      marks += std::to_string (now (l)) + ":" ;
  SetBookmarks (marks.c_str ()) ;
  line = min (now (line), (int) Call (SCI_GETLINECOUNT)) ;
  if ((Call (SCI_GETVIRTUALSPACEOPTIONS) & SCVS_USERACCESSIBLE) == 0)
    col = min (col, GetLineLength (line) + 1) ;
  SetCaretPos (line, col) ;
  SetTopLine (shown ? max (line - below, 1) : now (top)) ;
  UnderlayTextChanged () ;
  return (true) ;
}

// the whole text, as it comes from a file (or is built into the program): nothing to undo, nothing modified
// The room for the new text is taken before the old one goes: if it is not there, the old one stays. (Scintilla itself only
// notes that it had no memory, and an empty text would look like the file's and be saved over it.)
bool CScintilla::LoadText (const std::string &text)
{
  Call (SCI_SETSTATUS, SC_STATUS_OK) ;
  Call (SCI_ALLOCATE, text.size ()) ;
  if (Call (SCI_GETSTATUS) != SC_STATUS_OK)
  {
    Call (SCI_SETSTATUS, SC_STATUS_OK) ;
    SetLastError (ERROR_NOT_ENOUGH_MEMORY) ;
    return (false) ;
  }
  sptr_t readOnly = Call (SCI_GETREADONLY) ;
  Call (SCI_SETREADONLY, 0) ;
  Call (SCI_SETCHANGEHISTORY, SC_CHANGE_HISTORY_DISABLED) ;   // history restarts with the file (load and reload)
  Call (SCI_SETUNDOCOLLECTION, 0) ;
  Call (SCI_CLEARALL) ;
  Call (SCI_SETCODEPAGE, DocumentCodePage (&text)) ;
  Call (SCI_APPENDTEXT, text.size (), (sptr_t) text.data ()) ;   // length-counted: NUL bytes survive
  ResetScrollWidth () ;                             // the earlier text's lines do not count
  Call (SCI_SETUNDOCOLLECTION, 1) ;
  Call (SCI_EMPTYUNDOBUFFER) ;
  m_FileMissing = false ;                           // before the save point, which is reported
  Call (SCI_SETSAVEPOINT) ;
  ApplyChangeHistory () ;                           // possible only now, with an empty undo buffer
  Call (SCI_SETEOLMODE, GuessEolMode (text)) ;
  Call (SCI_SETREADONLY, readOnly) ;
  Call (SCI_GOTOPOS, 0) ;
  ClearErrorLine () ;
  return (true) ;
}

LRESULT CScintilla::SaveFile (LPCTSTR pszFileName, BOOL bClearUndo)
{
  SettingsFileBackup (pszFileName) ;                // a settings file edited here: the day's backup first
  const DWORD length = (DWORD) Call (SCI_GETLENGTH) ;
  if (!WriteTextFile (pszFileName, (const char *) Call (SCI_GETCHARACTERPOINTER), length))
    return (0) ;
  if (bClearUndo)
    Call (SCI_EMPTYUNDOBUFFER) ;                   // the whole history
  m_FileMissing = false ;                           // before the save point, which is reported
  Call (SCI_SETSAVEPOINT) ;
  return (CODEMAX_SUCCESS) ;
}

LRESULT CScintilla::InsertFile (LPCTSTR FileName, const CodemaxPos *pPos)
{
  std::string text ;

  if (!ReadWholeFile (FileName, text))
    return (0) ;
  Sci_Position at = pPos != NULL ? PosFromLineCol (pPos->Line, pPos->Col) : 0 ;
  // the caret stays where it is; the length is given, since SCI_INSERTTEXT would stop at a NUL byte
  Call (SCI_SETTARGETRANGE, at, at) ;
  Call (SCI_REPLACETARGET, text.size (), (sptr_t) text.data ()) ;
  return (CODEMAX_SUCCESS) ;
}

//------------------------------------------------------------------------------------------------------------------------
// language and styles

typedef struct { int Style ; int Class ; } StyleMap ;

// Class: the place of the two colors (text and background) in CodemaxColors, counted from TextForeground on, which is also
// the place of the byte in CodemaxFontStyles
enum { ccText, ccNumber, ccKeyword, ccOperator, ccScope, ccComment, ccString, ccTagText, ccTagEntity, ccTagElement, ccTagAttribute } ;

static const StyleMap PovStyles [] =
{
  { SCE_POV_DEFAULT, ccText },        { SCE_POV_IDENTIFIER, ccText },     { SCE_POV_COMMENT, ccComment },
  { SCE_POV_COMMENTLINE, ccComment }, { SCE_POV_NUMBER, ccNumber },       { SCE_POV_OPERATOR, ccOperator },
  { SCE_POV_STRING, ccString },       { SCE_POV_STRINGEOL, ccString },    { SCE_POV_DIRECTIVE, ccKeyword },
  { SCE_POV_BADDIRECTIVE, ccKeyword },{ SCE_POV_WORD2, ccKeyword },       { SCE_POV_WORD3, ccKeyword },
  { SCE_POV_WORD4, ccKeyword },       { SCE_POV_WORD5, ccKeyword },       { SCE_POV_WORD6, ccKeyword },
  { SCE_POV_WORD7, ccKeyword },       { SCE_POV_WORD8, ccKeyword },       { -1, 0 }
} ;

static const StyleMap PropsStyles [] =
{
  { SCE_PROPS_DEFAULT, ccText },      { SCE_PROPS_COMMENT, ccComment },   { SCE_PROPS_SECTION, ccScope },
  { SCE_PROPS_ASSIGNMENT, ccOperator },{ SCE_PROPS_DEFVAL, ccNumber },    { SCE_PROPS_KEY, ccKeyword },
  { -1, 0 }
} ;

static const StyleMap CppStyles [] =
{
  { SCE_C_DEFAULT, ccText },          { SCE_C_COMMENT, ccComment },       { SCE_C_COMMENTLINE, ccComment },
  { SCE_C_COMMENTDOC, ccComment },    { SCE_C_NUMBER, ccNumber },         { SCE_C_WORD, ccKeyword },
  { SCE_C_STRING, ccString },         { SCE_C_CHARACTER, ccString },      { SCE_C_PREPROCESSOR, ccKeyword },
  { SCE_C_OPERATOR, ccOperator },     { SCE_C_IDENTIFIER, ccText },       { -1, 0 }
} ;

static const StyleMap HtmlStyles [] =
{
  { SCE_H_DEFAULT, ccTagText },       { SCE_H_TAG, ccTagElement },        { SCE_H_TAGUNKNOWN, ccTagElement },
  { SCE_H_ATTRIBUTE, ccTagAttribute },{ SCE_H_ATTRIBUTEUNKNOWN, ccTagAttribute }, { SCE_H_NUMBER, ccNumber },
  { SCE_H_DOUBLESTRING, ccString },   { SCE_H_SINGLESTRING, ccString },   { SCE_H_COMMENT, ccComment },
  { SCE_H_ENTITY, ccTagEntity },      { -1, 0 }
} ;

static COLORREF Pick (COLORREF c, COLORREF dflt)
{
  return (c == CLR_INVALID ? dflt : c) ;            // CLR_INVALID in a scheme stands for the default
}

void CScintilla::SetLanguage (TLanguage Language)
{
  const char  *name = "null" ;

  m_Language = Language ;
  strcpy (m_LanguageName, LanguageNames [Language]) ;
  if (m_ColourSyntax)
  {
    switch (Language)
    {
      case tlPOVRay : name = "pov" ;       break ;
      case tlINI :    name = "props" ;     break ;
      case tlCCpp :
      case tlJava :   name = "cpp" ;       break ;
      case tlBasic :  name = "vb" ;        break ;
      case tlPascal : name = "pascal" ;    break ;
      case tlSQL :    name = "sql" ;       break ;
      case tlHTML :   name = "hypertext" ; break ;
      case tlSGML :   name = "xml" ;       break ;
      default :                            break ;
    }
  }
  // only the pov, props and null lexers are linked (windows/cmedit/pvlexilla.cxx). C/C++, Java, Basic,
  // Pascal, SQL, HTML and XML files fall back to "null" (no colouring); adding a lexer = one .cxx in lexilla.vcxproj
  // plus one line in pvlexilla.cxx
  Scintilla::ILexer5 *lexer = CreateLexer (name) ;   // NULL if the lexer is not linked in
  if (lexer == NULL)
    lexer = CreateLexer ("null") ;
  Call (SCI_SETILEXER, 0, (sptr_t) lexer) ;
  ApplyFoldProperties () ;                          // a new lexer starts without properties
  Call (SCI_CLEARDOCUMENTSTYLE) ;                   // a new lexer (or "null") must not inherit the old styling
  if (lexer != NULL && Language == tlPOVRay && m_ColourSyntax)
  {
    Call (SCI_SETKEYWORDS, 0, (sptr_t) KeywordsDirectives.c_str ()) ;
    Call (SCI_SETKEYWORDS, 1, (sptr_t) KeywordsSDL.c_str ()) ;
    Call (SCI_SETKEYWORDS, 5, (sptr_t) KeywordsUser.c_str ()) ;
  }
  ApplyStyles () ;
  Call (SCI_COLOURISE, 0, -1) ;
}

LPCTSTR CScintilla::GetLanguageName (void)
{
  return (m_LanguageName) ;
}

void CScintilla::EnableColorSyntax (bool State)
{
  m_ColourSyntax = State ;
  SetLanguage (m_Language) ;
}

void CScintilla::ApplyStyles (void)
{
  const CodemaxColors &c = m_Colours ;
  const StyleMap      *map = NULL ;
  COLORREF            back = Pick (c.WindowBackground, GetSysColor (COLOR_WINDOW)) ;
  COLORREF            text = Pick (c.TextForeground, GetSysColor (COLOR_WINDOWTEXT)) ;

  // the size is in points (hundredths) and goes to Scintilla as it is; Scintilla scales it to the window's DPI. An
  // earlier version converted a pixel LOGFONT here with the window DC's LOGPIXELSY, which under DPI awareness would have
  // shrunk a beta-2 font (11 px read at 168 DPI is 4.7 pt).
  if (!m_FontFace.IsEmpty () && m_FontSizeCenti > 0)
  {
    std::string face = Recode (m_FontFace, GetSystemCodePage (), CP_UTF8) ;   // SCI_STYLESETFONT takes UTF-8
    Call (SCI_STYLESETFONT, STYLE_DEFAULT, (sptr_t) face.c_str ()) ;
    Call (SCI_STYLESETSIZEFRACTIONAL, STYLE_DEFAULT, m_FontSizeCenti * SC_FONT_SIZE_MULTIPLIER / 100) ;
    Call (SCI_STYLESETWEIGHT, STYLE_DEFAULT, m_FontWeight) ;
    Call (SCI_STYLESETITALIC, STYLE_DEFAULT, m_FontItalic) ;
  }
  // the system code page's character set, not the font's: it decides how typed text becomes bytes (see DocumentCodePage)
  Call (SCI_STYLESETCHARACTERSET, STYLE_DEFAULT, SystemCharacterSet ()) ;
  Call (SCI_STYLESETFORE, STYLE_DEFAULT, text) ;
  Call (SCI_STYLESETBACK, STYLE_DEFAULT, back) ;
  Call (SCI_STYLECLEARALL) ;                        // every style starts as STYLE_DEFAULT
  Call (SCI_STYLESETFORE, STYLE_LINENUMBER, Pick (c.LineNumberForeground, text)) ;
  Call (SCI_STYLESETBACK, STYLE_LINENUMBER, Pick (c.LineNumberBackground, GetSysColor (COLOR_BTNFACE))) ;
  Call (SCI_SETMARGINBACKN, 1, Pick (c.LeftMarginBackground, GetSysColor (COLOR_BTNFACE))) ;
  Call (SCI_MARKERSETFORE, MarkerBookmark, Pick (c.BookmarkForeground, RGB (0, 0, 128))) ;
  Call (SCI_MARKERSETBACK, MarkerBookmark, Pick (c.BookmarkBackground, RGB (0, 255, 255))) ;
  Call (SCI_MARKERSETBACK, MarkerErrorLine, Pick (c.HighlightedLine, RGB (255, 255, 0))) ;
  Call (SCI_SETCARETFORE, text) ;
  Call (SCI_STYLESETFORE, STYLE_BRACELIGHT, Pick (c.ScopeKeywordForeground, text)) ;
  Call (SCI_STYLESETBOLD, STYLE_BRACELIGHT, 1) ;
  EnableLeftMargin (m_LeftMargin) ;                 // margin width depends on the font
  UpdateCaretStyle () ;
  ResetScrollWidth () ;                             // the lines are as wide as the font makes them now
  UnderlayTextMoved () ;                            // ... and so is where the text ends
  ApplyDisplayStyles () ;                           // brace, error text, fold, occurrence colours
  if (!m_ColourSyntax)
    return ;
  switch (m_Language)
  {
    case tlPOVRay : map = PovStyles ;   break ;
    case tlINI :    map = PropsStyles ; break ;
    case tlCCpp :
    case tlJava :   map = CppStyles ;   break ;
    case tlHTML :
    case tlSGML :   map = HtmlStyles ;  break ;
    default :                           break ;     // vb, pascal, sql: style maps not written (default colours)
  }
  for ( ; map != NULL && map->Style >= 0 ; map++)
  {
    const COLORREF *pair = &c.TextForeground + 2 * map->Class ;
    BYTE           fs = (&m_FontStyles.Text) [map->Class] ;
    Call (SCI_STYLESETFORE, map->Style, Pick (pair [0], text)) ;
    Call (SCI_STYLESETBACK, map->Style, Pick (pair [1], back)) ;
    // (a font that is itself bold or italic stays that for the normal text)
    if (fs == CODEMAX_FONT_BOLD || fs == CODEMAX_FONT_BOLDITALIC)
      Call (SCI_STYLESETBOLD, map->Style, 1) ;
    if (fs == CODEMAX_FONT_ITALIC || fs == CODEMAX_FONT_BOLDITALIC)
      Call (SCI_STYLESETITALIC, map->Style, 1) ;
    if (fs == CODEMAX_FONT_UNDERLINE)
      Call (SCI_STYLESETUNDERLINE, map->Style, 1) ;
  }
  if (m_Language == tlPOVRay)
    Call (SCI_STYLESETUNDERLINE, SCE_POV_BADDIRECTIVE, 1) ;   // new style: unknown #word
}

LRESULT CScintilla::SetColors (const CodemaxColors *pColors)
{
  m_Colours = *pColors ;
  ApplyStyles () ;
  return (CODEMAX_SUCCESS) ;
}

LRESULT CScintilla::SetFontStyles (const CodemaxFontStyles *pFontStyles)
{
  m_FontStyles = *pFontStyles ;
  ApplyStyles () ;
  return (CODEMAX_SUCCESS) ;
}

void CScintilla::SetFontSpec (const char *Face, int SizeCenti, int Weight, bool Italic)
{
  m_FontFace = Face != NULL ? Face : "" ;
  m_FontSizeCenti = SizeCenti ;
  m_FontWeight = Weight > 0 ? Weight : FW_NORMAL ;
  m_FontItalic = Italic ;
  ApplyStyles () ;
}

void CScintilla::SetFont (HFONT font)
{
  LOGFONT     lf ;

  // a LOGFONT's height is in pixels of the DPI it was made for: this window's
  if (font == NULL || GetObject (font, sizeof (lf), &lf) != sizeof (lf))
    return ;
  int height = lf.lfHeight < 0 ? -lf.lfHeight : lf.lfHeight ;
  SetFontSpec (lf.lfFaceName, MulDiv (height, 7200, DpiForWindowOrSystem (m_hWnd)), lf.lfWeight, lf.lfItalic != 0) ;
}

void CScintilla::SetMarginDpi (int Dpi)
{
  m_Dpi = Dpi > 0 ? Dpi : 96 ;
  EnableLeftMargin (m_LeftMargin) ;
  SetDisplay (m_Display) ;                          // the fold margin width and the line-number margin
}

void CScintilla::EnableLeftMargin (bool State)
{
  m_LeftMargin = State ;
  // 16 px at 100%; the change-history markers live in this margin, so it shows while they are on
  Call (SCI_SETMARGINWIDTHN, 1, State || m_Display.ChangeHistory ? ScaleForDpi (16, m_Dpi) : 0) ;
}

void CScintilla::UpdateCaretStyle (void)
{
  Call (SCI_SETCARETSTYLE, CARETSTYLE_LINE | (m_OvertypeCaret ? CARETSTYLE_OVERSTRIKE_BLOCK : CARETSTYLE_OVERSTRIKE_BAR)) ;
}

TScrollStyle CScintilla::GetScrollBars (void)
{
  bool h = Call (SCI_GETHSCROLLBAR) != 0 ;
  bool v = Call (SCI_GETVSCROLLBAR) != 0 ;

  return (h ? (v ? tssBoth : tssHorizontal) : (v ? tssVertical : tssNone)) ;
}

void CScintilla::SetScrollBars (TScrollStyle style)
{
  Call (SCI_SETHSCROLLBAR, style == tssHorizontal || style == tssBoth) ;
  Call (SCI_SETVSCROLLBAR, style == tssVertical || style == tssBoth) ;
}

//------------------------------------------------------------------------------------------------------------------------
// commands

void CScintilla::SetErrorLine (int LineNo, const char *Message)
{
  ClearErrorLine () ;
  if (LineNo < 1)
    return ;
  Call (SCI_MARKERADD, LineNo - 1, MarkerErrorLine) ;
  if (!m_Display.ShowErrorText || Message == NULL || *Message == '\0')
    return ;
  // the message beside the line, in a box. One line: line breaks and tabs become spaces. The parser's text is in
  // the system code page; a UTF-8 document needs it in UTF-8, like everything else put into it
  std::string text (Message) ;
  for (size_t i = 0 ; i < text.size () ; i++)
    if (text [i] == '\r' || text [i] == '\n' || text [i] == '\t')
      text [i] = ' ' ;
  size_t end = text.find_last_not_of (' ') ;
  text.erase (end == std::string::npos ? 0 : end + 1) ;
  text = ToDocument (text) ;
  Call (SCI_EOLANNOTATIONSETTEXT, LineNo - 1, (sptr_t) text.c_str ()) ;
  Call (SCI_EOLANNOTATIONSETSTYLE, LineNo - 1, 0) ;   // style m_ErrorTextStyle, through the style offset
  Call (SCI_EOLANNOTATIONSETVISIBLE, EOLANNOTATION_BOXED) ;
  // The bar for scrolling to the side comes now if the message needs it. By itself it would come a moment after the line has been painted, and lie
  // over that line where it is the lowest one.
  int start = (int) Call (SCI_GETMARGINLEFT) ;
  for (int i = 0 ; i < (int) Call (SCI_GETMARGINS) ; i++)
    start += (int) Call (SCI_GETMARGINWIDTHN, i) ;
  const sptr_t end_of_line = Call (SCI_POINTXFROMPOSITION, 0, Call (SCI_GETLINEENDPOSITION, LineNo - 1)) + Call (SCI_GETXOFFSET) - start ;
  const sptr_t reach = end_of_line + Call (SCI_TEXTWIDTH, m_ErrorTextStyle, (sptr_t) text.c_str ()) ;
  if (reach > Call (SCI_GETSCROLLWIDTH))
    Call (SCI_SETSCROLLWIDTH, reach) ;
  UnderlayTextMoved () ;                            // the text beside the line reaches further than the line
}

void CScintilla::ClearErrorLine (void)
{
  Call (SCI_MARKERDELETEALL, MarkerErrorLine) ;
  Call (SCI_EOLANNOTATIONCLEARALL) ;
  UnderlayTextMoved () ;
}

void CScintilla::SelectedLines (Sci_Position &First, Sci_Position &Last)
{
  Sci_Position end = Call (SCI_GETSELECTIONEND) ;

  First = Call (SCI_LINEFROMPOSITION, Call (SCI_GETSELECTIONSTART)) ;
  Last = Call (SCI_LINEFROMPOSITION, end) ;
  if (Last > First && end == Call (SCI_POSITIONFROMLINE, Last))
    Last-- ;                                        // selection ends at the start of a line: that line is not in it
}

void CScintilla::IndentLines (int Direction)
{
  Sci_Position first ;
  Sci_Position last ;
  int          step = (int) Call (SCI_GETINDENT) ;

  if (step == 0)
    step = (int) Call (SCI_GETTABWIDTH) ;
  SelectedLines (first, last) ;
  Call (SCI_BEGINUNDOACTION) ;
  for (Sci_Position line = first ; line <= last ; line++)
  {
    int indent = (int) Call (SCI_GETLINEINDENTATION, line) + Direction * step ;
    Call (SCI_SETLINEINDENTATION, line, indent < 0 ? 0 : indent) ;
  }
  Call (SCI_ENDUNDOACTION) ;
}

void CScintilla::Tabify (bool ToTabs)
{
  Sci_Position first ;
  Sci_Position last ;
  sptr_t       useTabs = Call (SCI_GETUSETABS) ;

  // leading white space only; Scintilla rewrites indentation with tabs or spaces per SCI_SETUSETABS
  SelectedLines (first, last) ;
  Call (SCI_SETUSETABS, ToTabs) ;
  Call (SCI_BEGINUNDOACTION) ;
  for (Sci_Position line = first ; line <= last ; line++)
  {
    int indent = (int) Call (SCI_GETLINEINDENTATION, line) ;
    Call (SCI_SETLINEINDENTATION, line, 0) ;
    Call (SCI_SETLINEINDENTATION, line, indent) ;
  }
  Call (SCI_ENDUNDOACTION) ;
  Call (SCI_SETUSETABS, useTabs) ;
}

void CScintilla::IndentToPrevious (void)
{
  // pads the blanks before the caret out to where the next word starts in the line above
  Sci_Position caret = Call (SCI_GETCURRENTPOS) ;
  Sci_Position line = Call (SCI_LINEFROMPOSITION, caret) ;
  int          tab = (int) Call (SCI_GETTABWIDTH) ;

  if (line == 0)
    return ;
  int col = (int) Call (SCI_GETCOLUMN, caret) ;
  Sci_Position end = Call (SCI_GETLINEENDPOSITION, line - 1) ;
  Sci_Position p = Call (SCI_FINDCOLUMN, line - 1, col) ;
  while (p < end && !isspace ((unsigned char) Call (SCI_GETCHARAT, p)))
    p++ ;
  while (p < end && isspace ((unsigned char) Call (SCI_GETCHARAT, p)))
    p++ ;
  int target = p < end ? (int) Call (SCI_GETCOLUMN, p) : (col / tab + 1) * tab ;
  Sci_Position start = caret ;
  Sci_Position lineStart = Call (SCI_POSITIONFROMLINE, line) ;
  while (start > lineStart && isspace ((unsigned char) Call (SCI_GETCHARAT, start - 1)))
    start-- ;
  int startCol = (int) Call (SCI_GETCOLUMN, start) ;
  std::string pad ;
  if (Call (SCI_GETUSETABS))
    for (int c = startCol ; (c / tab + 1) * tab <= target ; c = (c / tab + 1) * tab)
      pad += '\t' ;
  while ((int) Call (SCI_GETCOLUMN, start) + (int) pad.size () < target && pad.find ('\t') == std::string::npos)
    pad += ' ' ;
  Call (SCI_SETTARGETRANGE, start, caret) ;
  Call (SCI_REPLACETARGET, pad.size (), (sptr_t) pad.c_str ()) ;
  Call (SCI_GOTOPOS, start + pad.size ()) ;
}

void CScintilla::ToggleBookmark (void)
{
  Sci_Position line = Call (SCI_LINEFROMPOSITION, Call (SCI_GETCURRENTPOS)) ;

  if ((Call (SCI_MARKERGET, line) & (1 << MarkerBookmark)) != 0)
    Call (SCI_MARKERDELETE, line, MarkerBookmark) ;
  else
    Call (SCI_MARKERADD, line, MarkerBookmark) ;
}

std::string CScintilla::Bookmarks (void)
{
  std::string lines ;

  for (sptr_t l = -1 ; (l = Call (SCI_MARKERNEXT, l + 1, 1 << MarkerBookmark)) >= 0 ; )
    lines += (lines.empty () ? "" : ":") + std::to_string (l + 1) ;
  return (lines) ;
}

void CScintilla::SetBookmarks (const char *Lines)
{
  Call (SCI_MARKERDELETEALL, MarkerBookmark) ;
  for (const char *s = Lines ; s != NULL && *s != '\0' ; s = strchr (s, ':'))
  {
    if (*s == ':')
      s++ ;
    const long line = strtol (s, NULL, 10) ;
    // (a second marker of the same kind would be there twice, and stay when the bookmark is taken off)
    if (line >= 1 && line <= Call (SCI_GETLINECOUNT) && (Call (SCI_MARKERGET, line - 1) & (1 << MarkerBookmark)) == 0)
      Call (SCI_MARKERADD, line - 1, MarkerBookmark) ;
  }
}

void CScintilla::GotoBookmark (bool Next, bool Wrap, bool Extreme)
{
  Sci_Position lines = Call (SCI_GETLINECOUNT) ;
  Sci_Position current = Call (SCI_LINEFROMPOSITION, Call (SCI_GETCURRENTPOS)) ;
  Sci_Position line = -1 ;

  if (!Extreme)
    line = Next ? Call (SCI_MARKERNEXT, current + 1, 1 << MarkerBookmark) : Call (SCI_MARKERPREVIOUS, current - 1, 1 << MarkerBookmark) ;
  if (Extreme || (line < 0 && Wrap))
    line = Next ? Call (SCI_MARKERNEXT, 0, 1 << MarkerBookmark) : Call (SCI_MARKERPREVIOUS, lines - 1, 1 << MarkerBookmark) ;
  if (line >= 0)
  {
    Call (SCI_ENSUREVISIBLE, line) ;                // a bookmark inside a folded block
    Call (SCI_GOTOLINE, line) ;
  }
  else
    MessageBeep (MB_ICONEXCLAMATION) ;
}

void CScintilla::GotoMatchBrace (void)
{
  Sci_Position caret = Call (SCI_GETCURRENTPOS) ;
  Sci_Position match = Call (SCI_BRACEMATCH, caret, 0) ;

  if (match < 0 && caret > 0)
    match = Call (SCI_BRACEMATCH, caret - 1, 0) ;  // brace just before the caret
  if (match >= 0)
  {
    ShowLines (match, match) ;
    Call (SCI_GOTOPOS, match) ;
  }
  else
    MessageBeep (MB_ICONEXCLAMATION) ;
}

void CScintilla::AutoIndentChar (int ch)
{
  Sci_Position line = Call (SCI_LINEFROMPOSITION, Call (SCI_GETCURRENTPOS)) ;
  int          step = (int) Call (SCI_GETINDENT) ;

  if (m_AutoIndent == taiNone || line == 0)
    return ;
  if (step == 0)
    step = (int) Call (SCI_GETTABWIDTH) ;
  if (ch == '\n' || (ch == '\r' && Call (SCI_GETEOLMODE) == SC_EOL_CR))
  {
    // copy the previous line's indentation; "Language Scope" adds a level after '{'
    int indent = (int) Call (SCI_GETLINEINDENTATION, line - 1) ;
    if (m_AutoIndent == taiScope)
    {
      Sci_Position s = Call (SCI_POSITIONFROMLINE, line - 1) ;
      Sci_Position p = Call (SCI_GETLINEENDPOSITION, line - 1) ;
      while (p > s && isspace ((unsigned char) Call (SCI_GETCHARAT, p - 1)))
        p-- ;
      if (p > s && Call (SCI_GETCHARAT, p - 1) == '{')
        indent += step ;
    }
    if (indent > 0)
    {
      Call (SCI_SETLINEINDENTATION, line, indent) ;
      Call (SCI_GOTOPOS, Call (SCI_GETLINEINDENTPOSITION, line)) ;
    }
  }
  else if (ch == '}' && m_AutoIndent == taiScope)
  {
    // '}' typed as the first non-blank of the line: back one level
    if (Call (SCI_GETLINEINDENTPOSITION, line) + 1 == Call (SCI_GETCURRENTPOS))
    {
      int indent = (int) Call (SCI_GETLINEINDENTATION, line) - step ;
      Call (SCI_SETLINEINDENTATION, line, indent < 0 ? 0 : indent) ;
    }
  }
}

DWORD CScintilla::ExecuteCommand (WORD Command, int Param)
{
  switch (Command)
  {
    case CODEMAX_CMD_BOOKMARKTOGGLE :       ToggleBookmark () ;                        break ;
    case CODEMAX_CMD_BOOKMARKNEXT :         GotoBookmark (true, true, false) ;         break ;
    case CODEMAX_CMD_BOOKMARKPREV :         GotoBookmark (false, true, false) ;        break ;
    case CODEMAX_CMD_BOOKMARKJUMPTOFIRST :  GotoBookmark (true, false, true) ;         break ;
    case CODEMAX_CMD_BOOKMARKJUMPTOLAST :   GotoBookmark (false, false, true) ;        break ;
    case CODEMAX_CMD_BOOKMARKCLEARALL :     Call (SCI_MARKERDELETEALL, MarkerBookmark) ; break ;
    case CODEMAX_CMD_GOTOMATCHBRACE :       GotoMatchBrace () ;                        break ;
    case CODEMAX_CMD_INDENTSELECTION :      IndentLines (1) ;                          break ;
    case CODEMAX_CMD_UNINDENTSELECTION :    IndentLines (-1) ;                         break ;
    case CODEMAX_CMD_INDENTTOPREV :         IndentToPrevious () ;                      break ;
    case CODEMAX_CMD_UPPERCASESELECTION :   Call (SCI_UPPERCASE) ;                     break ;
    case CODEMAX_CMD_LOWERCASESELECTION :   Call (SCI_LOWERCASE) ;                     break ;
    case CODEMAX_CMD_TABIFYSELECTION :      Tabify (true) ;                            break ;
    case CODEMAX_CMD_UNTABIFYSELECTION :    Tabify (false) ;                           break ;
    case CODEMAX_CMD_DELETE :               Call (SCI_CLEAR) ;                         break ;
    case CODEMAX_CMD_SELECTALL :            Call (SCI_SELECTALL) ;                     break ;
    case CODEMAX_CMD_SETREPEATCOUNT :       MacroSetRepeatCount () ;                   break ;
    case CODEMAX_CMD_RECORDMACRO :          MacroToggleRecording () ;                  break ;
    default :
         if (Command >= CODEMAX_CMD_PLAYMACRO1 && Command <= CODEMAX_CMD_PLAYMACRO10)
         {
           MacroPlaySlot (Command - CODEMAX_CMD_PLAYMACRO1) ;
           break ;
         }
         MessageBeep (MB_ICONEXCLAMATION) ;
         return (0) ;
  }
  return (CODEMAX_SUCCESS) ;
}

void CScintilla::GoToLine (int Line)
{
  if (Line <= 0)                                    // the command of the menu: which one is asked
    Line = ShowEnterValueDialog ("Go to Line", "Line", 1, (int) Call (SCI_GETLINECOUNT), GetLineNo (), true) ;
  if (Line >= 1)
    GoToPlace (Line, 1) ;
}

void CScintilla::GoToPlace (int Line, int Col)
{
  const sptr_t top = Call (SCI_GETFIRSTVISIBLELINE) ;

  // (a folded block opens for it)
  SetCaretPos (max (1, min (Line, (int) Call (SCI_GETLINECOUNT))), max (1, Col)) ;
  if (Call (SCI_GETFIRSTVISIBLELINE) != top)
    Call (SCI_VERTICALCENTRECARET) ;
}

//------------------------------------------------------------------------------------------------------------------------
// find and replace: one small modal dialog (IDD_SCIFIND in pvengine.rc)
// Not implemented: a "search up" direction, "mark all", a "preserve case" replace, an "in selection" scope

int CScintilla::SearchFlags (void)
{
  // RegexSyntax=ecmascript uses the C++ <regex> library (SCFIND_POSIX has no effect there)
  int regexp = m_Display.RegexSyntax == rsECMAScript ? SCFIND_REGEXP | SCFIND_CXX11REGEX : SCFIND_REGEXP | SCFIND_POSIX ;
  return ((m_CaseSensitive ? SCFIND_MATCHCASE : 0) | (m_WholeWord ? SCFIND_WHOLEWORD : 0) | (m_RegExp ? regexp : 0)) ;
}

int CScintilla::MacroFlags (void)
{
  return ((m_CaseSensitive ? mfCase : 0) | (m_WholeWord ? mfWord : 0) | (m_RegExp ? mfRegExp : 0)) ;
}

void CScintilla::SetMacroFlags (int Flags)
{
  m_CaseSensitive = (Flags & mfCase) != 0 ;
  m_WholeWord = (Flags & mfWord) != 0 ;
  m_RegExp = (Flags & mfRegExp) != 0 ;
}

// macro playback of a Find step: the step's text and options become the current search, as when the user ran it
bool CScintilla::MacroFind (const std::string &What, int Flags)
{
  FindWhat = What ;
  SetMacroFlags (Flags) ;
  return (SearchNext ((Flags & mfUp) != 0)) ;
}

void CScintilla::MacroReplace (const std::string &What, const std::string &With, int Flags)
{
  FindWhat = What ;
  ReplaceWith = With ;
  SetMacroFlags (Flags) ;
  if ((Flags & mfAll) != 0)
    ReplaceAll () ;
  else
    ReplaceOnce () ;
}

bool CScintilla::SearchNext (bool Reverse)
{
  Sci_Position length = Call (SCI_GETLENGTH) ;
  Sci_Position from = Reverse ? Call (SCI_GETSELECTIONSTART) : Call (SCI_GETSELECTIONEND) ;

  m_SearchInvalid = false ;
  if (FindWhat == "")
    return (false) ;
  std::string what = ToDocument (FindWhat) ;
  Call (SCI_SETSEARCHFLAGS, SearchFlags ()) ;
  Call (SCI_SETSTATUS, SC_STATUS_OK) ;
  for (int pass = 0 ; pass < 2 ; pass++)            // second pass wraps round
  {
    Call (SCI_SETTARGETRANGE, from, Reverse ? 0 : length) ;
    if (Call (SCI_SEARCHINTARGET, what.length (), (sptr_t) what.c_str ()) >= 0)
    {
      ShowLines (Call (SCI_GETTARGETSTART), Call (SCI_GETTARGETEND)) ;   // a match inside a folded block
      Call (SCI_SETSEL, Call (SCI_GETTARGETSTART), Call (SCI_GETTARGETEND)) ;
      return (true) ;
    }
    from = Reverse ? length : 0 ;
  }
  // say why when the expression itself is bad. The C++ <regex> mode reports it in SCI_GETSTATUS; Scintilla's
  // basic mode reports nothing, so its main compile errors are checked here (BasicRegexProblem, display.cpp)
  if (m_RegExp)
  {
    const char *problem = NULL ;
    if (m_Display.RegexSyntax == rsECMAScript)
      problem = Call (SCI_GETSTATUS) == SC_STATUS_WARN_REGEX ? "the C++ <regex> library refused it" : NULL ;
    else
      problem = BasicRegexProblem (what) ;
    Call (SCI_SETSTATUS, SC_STATUS_OK) ;
    if (problem != NULL)
    {
      m_SearchInvalid = true ;
      PutStatusMessage ((CStdString ("Invalid regular expression: ") + problem).c_str ()) ;
    }
  }
  MessageBeep (MB_ICONEXCLAMATION) ;
  return (false) ;
}

bool CScintilla::ReplaceOnce (void)
{
  Sci_Position start = Call (SCI_GETSELECTIONSTART) ;
  Sci_Position end = Call (SCI_GETSELECTIONEND) ;

  if (start != end)
  {
    std::string what = ToDocument (FindWhat) ;
    std::string with = ToDocument (ReplaceWith) ;
    Call (SCI_SETSEARCHFLAGS, SearchFlags ()) ;
    Call (SCI_SETTARGETRANGE, start, end) ;
    if (Call (SCI_SEARCHINTARGET, what.length (), (sptr_t) what.c_str ()) == start && Call (SCI_GETTARGETEND) == end)
    {
      Call (m_RegExp ? SCI_REPLACETARGETRE : SCI_REPLACETARGET, with.length (), (sptr_t) with.c_str ()) ;
      Call (SCI_SETSEL, Call (SCI_GETTARGETEND), Call (SCI_GETTARGETEND)) ;
    }
  }
  return (SearchNext (false)) ;
}

int CScintilla::ReplaceAll (void)
{
  int          count = 0 ;
  Sci_Position pos = 0 ;

  if (FindWhat == "")
    return (0) ;
  std::string what = ToDocument (FindWhat) ;
  std::string with = ToDocument (ReplaceWith) ;
  Call (SCI_SETSEARCHFLAGS, SearchFlags ()) ;
  Call (SCI_BEGINUNDOACTION) ;
  for (;;)
  {
    Call (SCI_SETTARGETRANGE, pos, Call (SCI_GETLENGTH)) ;
    if (Call (SCI_SEARCHINTARGET, what.length (), (sptr_t) what.c_str ()) < 0)
      break ;
    bool empty = Call (SCI_GETTARGETSTART) == Call (SCI_GETTARGETEND) ;
    Call (m_RegExp ? SCI_REPLACETARGETRE : SCI_REPLACETARGET, with.length (), (sptr_t) with.c_str ()) ;
    pos = Call (SCI_GETTARGETEND) + (empty ? 1 : 0) ;   // an empty regexp match must still move on
    count++ ;
    if (pos > Call (SCI_GETLENGTH))
      break ;
  }
  Call (SCI_ENDUNDOACTION) ;
  return (count) ;
}

static void FillCombo (HWND hCombo, const CStdString &List, const std::string &Current)
{
  CStdString  list = List ;
  int         pos ;

  SendMessage (hCombo, CB_RESETCONTENT, 0, 0) ;
  while (list != "")
  {
    if ((pos = list.Find ('\n')) < 0)
      pos = (int) list.length () ;
    SendMessage (hCombo, CB_ADDSTRING, 0, (LPARAM) (LPCSTR) list.Left (pos)) ;
    list.Delete (0, pos + 1) ;
  }
  SetWindowText (hCombo, Current.c_str ()) ;
}

static void RememberText (HWND hCombo, CStdString &List, std::string &Value)
{
  char        str [CODEMAX_MAX_FINDREPLACE_TEXT + 1] ;
  CStdString  item ;
  CStdString  result = "" ;
  CStdString  list = List ;
  int         count = 1 ;
  int         pos ;

  GetWindowText (hCombo, str, sizeof (str)) ;
  Value = str ;
  if (Value == "")
    return ;
  result = str ;
  while (list != "" && count < CODEMAX_FIND_REPLACE_MRU_MAX)
  {
    if ((pos = list.Find ('\n')) < 0)
      pos = (int) list.length () ;
    item = list.Left (pos) ;
    list.Delete (0, pos + 1) ;
    if (item != str)
    {
      result += "\n" + item ;
      count++ ;
    }
  }
  List = result ;
}

INT_PTR CALLBACK CScintilla::FindDlgProc (HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam)
{
  CScintilla  *e = (CScintilla *) GetWindowLongPtr (hDlg, DWLP_USER) ;

  switch (message)
  {
    case WM_INITDIALOG :
         SetWindowLongPtr (hDlg, DWLP_USER, lParam) ;
         e = (CScintilla *) lParam ;
         FillCombo (GetDlgItem (hDlg, IDC_SCIFIND_WHAT), FindMRU, FindWhat) ;
         FillCombo (GetDlgItem (hDlg, IDC_SCIFIND_WITH), ReplaceMRU, ReplaceWith) ;
         CheckDlgButton (hDlg, IDC_SCIFIND_CASE, e->m_CaseSensitive) ;
         CheckDlgButton (hDlg, IDC_SCIFIND_WORD, e->m_WholeWord) ;
         CheckDlgButton (hDlg, IDC_SCIFIND_REGEXP, e->m_RegExp) ;
         if (!e->m_ReplaceMode)
         {
           ShowWindow (GetDlgItem (hDlg, IDC_SCIFIND_WITHLABEL), SW_HIDE) ;
           ShowWindow (GetDlgItem (hDlg, IDC_SCIFIND_WITH), SW_HIDE) ;
           ShowWindow (GetDlgItem (hDlg, IDC_SCIFIND_REPLACE), SW_HIDE) ;
           ShowWindow (GetDlgItem (hDlg, IDC_SCIFIND_REPLACEALL), SW_HIDE) ;
           SetWindowText (hDlg, "Find") ;
         }
         return (TRUE) ;

    case WM_COMMAND :
         switch (LOWORD (wParam))
         {
           case IDOK :
           case IDC_SCIFIND_REPLACE :
           case IDC_SCIFIND_REPLACEALL :
                RememberText (GetDlgItem (hDlg, IDC_SCIFIND_WHAT), FindMRU, FindWhat) ;
                RememberText (GetDlgItem (hDlg, IDC_SCIFIND_WITH), ReplaceMRU, ReplaceWith) ;
                e->m_CaseSensitive = IsDlgButtonChecked (hDlg, IDC_SCIFIND_CASE) == BST_CHECKED ;
                e->m_WholeWord = IsDlgButtonChecked (hDlg, IDC_SCIFIND_WORD) == BST_CHECKED ;
                e->m_RegExp = IsDlgButtonChecked (hDlg, IDC_SCIFIND_REGEXP) == BST_CHECKED ;
                MacroRecordFind (LOWORD (wParam) != IDOK, LOWORD (wParam) == IDC_SCIFIND_REPLACEALL, false, FindWhat, ReplaceWith, e->MacroFlags ()) ;
                if (LOWORD (wParam) == IDOK)
                {
                  if (e->SearchNext (false) && !e->m_ReplaceMode)
                    EndDialog (hDlg, IDOK) ;
                }
                else if (LOWORD (wParam) == IDC_SCIFIND_REPLACE)
                  e->ReplaceOnce () ;
                else
                {
                  char str [64] ;
                  sprintf (str, "%d replacement(s) made", e->ReplaceAll ()) ;
                  PutStatusMessage (str) ;
                }
                return (TRUE) ;

           case IDCANCEL :
                EndDialog (hDlg, IDCANCEL) ;
                return (TRUE) ;
         }
         break ;
  }
  return (FALSE) ;
}

// The dialog's options (match case, whole word, regular expression) are settings ([Editor] in pvedit.ini, on the Editing
// page too): written when the dialog closes, those that changed, whichever way it was opened (Search > Find, Replace,
// Find Next or Find Previous with nothing to find, their keys). The find history is state, written at exit.
static const char * const FindOptionKeys [] = { "Editor/CaseSensitive", "Editor/WholeWordEnabled", "Editor/RegexpEnabled", NULL } ;

void CScintilla::Find (void)
{
  SettingsChange change (FindOptionKeys) ;

  m_ReplaceMode = false ;
  if (Call (SCI_GETSELECTIONEMPTY) == 0 && Call (SCI_LINEFROMPOSITION, Call (SCI_GETSELECTIONSTART)) == Call (SCI_LINEFROMPOSITION, Call (SCI_GETSELECTIONEND)))
    FindWhat = FromDocument ((LPCSTR) GetCurrentSelection ()) ;   // seed with a one-line selection
  DialogBoxParam (hInstance, MAKEINTRESOURCE (IDD_SCIFIND), hMainWindow, FindDlgProc, (LPARAM) this) ;
  change.Write () ;
}

void CScintilla::Replace (void)
{
  SettingsChange change (FindOptionKeys) ;

  m_ReplaceMode = true ;
  DialogBoxParam (hInstance, MAKEINTRESOURCE (IDD_SCIFIND), hMainWindow, FindDlgProc, (LPARAM) this) ;
  change.Write () ;
}

void CScintilla::FindNext (void)
{
  if (FindWhat == "")
    Find () ;
  else
  {
    MacroRecordFind (false, false, false, FindWhat, "", MacroFlags ()) ;
    SearchNext (false) ;
  }
}

//------------------------------------------------------------------------------------------------------------------------
// Find in the message pane: the same dialog without its Replace controls, the same text and history as the editors'
// searches; the options are the pane's own, starting as the editor's settings say.

static bool             PaneOptionsSet ;
static bool             PaneCase ;
static bool             PaneWord ;
static bool             PaneRegExp ;

static void PaneOptions (void)
{
  if (PaneOptionsSet)
    return ;
  PaneCase = EditConfig.CaseSensitive ;
  PaneWord = EditConfig.WholeWordEnabled ;
  PaneRegExp = EditConfig.RegexpEnabled ;
  PaneOptionsSet = true ;
}

static int PaneSearchFlags (void)
{
  int regexp = EditConfig.Display.RegexSyntax == rsECMAScript ? SCFIND_REGEXP | SCFIND_CXX11REGEX : SCFIND_REGEXP | SCFIND_POSIX ;
  return ((PaneCase ? SCFIND_MATCHCASE : 0) | (PaneWord ? SCFIND_WHOLEWORD : 0) | (PaneRegExp ? regexp : 0)) ;
}

static bool PaneSearch (bool Reverse)
{
  if (FindWhat == "")
    return (false) ;
  if (MessagePaneSearch (FindWhat.c_str (), PaneSearchFlags (), Reverse))
    return (true) ;
  // a bad expression is reported as in the editors (CScintilla::SearchNext)
  if (PaneRegExp)
  {
    const char *problem = NULL ;
    if (EditConfig.Display.RegexSyntax == rsECMAScript)
      problem = MessagePaneSearchRefused () ? "the C++ <regex> library refused it" : NULL ;
    else
      problem = BasicRegexProblem (FindWhat) ;
    if (problem != NULL)
      PutStatusMessage ((CStdString ("Invalid regular expression: ") + problem).c_str ()) ;
  }
  MessageBeep (MB_ICONEXCLAMATION) ;
  return (false) ;
}

static INT_PTR CALLBACK PaneFindDlgProc (HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam)
{
  switch (message)
  {
    case WM_INITDIALOG :
         FillCombo (GetDlgItem (hDlg, IDC_SCIFIND_WHAT), FindMRU, FindWhat) ;
         CheckDlgButton (hDlg, IDC_SCIFIND_CASE, PaneCase) ;
         CheckDlgButton (hDlg, IDC_SCIFIND_WORD, PaneWord) ;
         CheckDlgButton (hDlg, IDC_SCIFIND_REGEXP, PaneRegExp) ;
         ShowWindow (GetDlgItem (hDlg, IDC_SCIFIND_WITHLABEL), SW_HIDE) ;
         ShowWindow (GetDlgItem (hDlg, IDC_SCIFIND_WITH), SW_HIDE) ;
         ShowWindow (GetDlgItem (hDlg, IDC_SCIFIND_REPLACE), SW_HIDE) ;
         ShowWindow (GetDlgItem (hDlg, IDC_SCIFIND_REPLACEALL), SW_HIDE) ;
         SetWindowText (hDlg, "Find in Messages") ;
         return (TRUE) ;

    case WM_COMMAND :
         switch (LOWORD (wParam))
         {
           case IDOK :
                RememberText (GetDlgItem (hDlg, IDC_SCIFIND_WHAT), FindMRU, FindWhat) ;
                PaneCase = IsDlgButtonChecked (hDlg, IDC_SCIFIND_CASE) == BST_CHECKED ;
                PaneWord = IsDlgButtonChecked (hDlg, IDC_SCIFIND_WORD) == BST_CHECKED ;
                PaneRegExp = IsDlgButtonChecked (hDlg, IDC_SCIFIND_REGEXP) == BST_CHECKED ;
                if (PaneSearch (false))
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

void MessagePaneFindDialog (void)
{
  std::string selected ;

  PaneOptions () ;
  if (MessagePaneSelectedLine (&selected))
    FindWhat = selected ;                           // seeded with a one-line selection, as in an editor
  HWND focus = GetFocus () ;
  DialogBoxParam (hInstance, MAKEINTRESOURCE (IDD_SCIFIND), hMainWindow, PaneFindDlgProc, 0) ;
  if (focus != NULL && IsWindow (focus))
    SetFocus (focus) ;
}

void MessagePaneFindNext (bool Reverse)
{
  if (FindWhat == "")
    MessagePaneFindDialog () ;
  else
  {
    PaneOptions () ;
    PaneSearch (Reverse) ;
  }
}

CStdString CScintilla::GetCurrentSelection (void)
{
  Sci_Position start = Call (SCI_GETSELECTIONSTART) ;
  Sci_Position end = Call (SCI_GETSELECTIONEND) ;
  std::string buffer (end - start + 1, '\0') ;
  Sci_TextRangeFull tr = { { start, end }, &buffer [0] } ;
  Call (SCI_GETTEXTRANGEFULL, 0, (sptr_t) &tr) ;
  return (CStdString (buffer.c_str ())) ;
}

void CScintilla::SetFindReplaceMRUList (LPCTSTR List, bool IsFind)
{
  (IsFind ? FindMRU : ReplaceMRU) = List ;
}

CStdString CScintilla::GetFindReplaceMRUList (bool IsFind)
{
  return (IsFind ? FindMRU : ReplaceMRU) ;
}

void CScintilla::GetConfigFromCommonSettings (EditConfigStruct *ec)
{
  ec->FindMRUList = GetFindReplaceMRUList (true) ;
  ec->ReplaceMRUList = GetFindReplaceMRUList (false) ;
}

//------------------------------------------------------------------------------------------------------------------------
// the font. (The colors, the tabs and everything else are set elsewhere: menus, options, keys.)

void CScintilla::ShowProperties (void)
{
  CHOOSEFONT  cf ;
  LOGFONT     lf ;

  // the font chooser works in LOGFONT pixels: convert the point size with the DPI of this window, and take the
  // chosen size back in points (iPointSize, tenths of a point), so nothing depends on the DPI afterwards
  memset (&cf, 0, sizeof (cf)) ;
  memset (&lf, 0, sizeof (lf)) ;
  strncpy (lf.lfFaceName, m_FontFace, LF_FACESIZE - 1) ;
  lf.lfHeight = -MulDiv (m_FontSizeCenti > 0 ? m_FontSizeCenti : 825, DpiForWindowOrSystem (m_hWnd), 7200) ;
  lf.lfWeight = m_FontWeight ;
  lf.lfItalic = m_FontItalic ;
  lf.lfCharSet = DEFAULT_CHARSET ;
  cf.lStructSize = sizeof (cf) ;
  cf.hwndOwner = hMainWindow ;
  cf.lpLogFont = &lf ;
  cf.Flags = CF_SCREENFONTS | CF_FIXEDPITCHONLY | CF_INITTOLOGFONTSTRUCT ;
  if (!ChooseFont (&cf))
    return ;
  SetFontSpec (lf.lfFaceName, cf.iPointSize * 10, lf.lfWeight, lf.lfItalic != 0) ;
  EditorPropertiesChanged () ;                      // the CODEMAX_NOTIFY_PROPSCHANGE body, now a function
}

//------------------------------------------------------------------------------------------------------------------------
// printing, page by page with SCI_FORMATRANGEFULL

// A color of the window as it is printed. Paper is white: what is lighter than its background in the window becomes as
// dark as it was light, and dark enough to be read.
static COLORREF OnPaper (COLORREF c, COLORREF Back)
{
  const COLORREF white = RGB (255, 255, 255) ;
  const double   light = (GetRValue (c) + GetGValue (c) + GetBValue (c)) / 3.0 ;

  if (MessageContrast (c, white) >= MessageContrast (Back, white))
    return (c) ;
  for (double part = min (1.0, (255 - light) / max (light, 1.0)) ; ; part *= 0.9)
  {
    const COLORREF dark = RGB ((int) (GetRValue (c) * part), (int) (GetGValue (c) * part), (int) (GetBValue (c) * part)) ;
    if (MessageContrast (dark, white) >= 4.5)
      return (dark) ;
  }
}

namespace
{

// Takes away for the time of printing what the window shows and the paper shall not. (Where Scintilla does not print the
// margin with a mark in it, it colors the whole line instead.) The styles are changed one by one: to set another scheme
// would also move the text in the window back to its left end.
class PrintLook
{
public:
  PrintLook (CScintilla &e, const CodemaxPrintEx &What, int LastStyle) : Edit (e)
  {
    const sptr_t weight = Edit.Send (SCI_STYLEGETWEIGHT, STYLE_DEFAULT) ;
    const sptr_t italic = Edit.Send (SCI_STYLEGETITALIC, STYLE_DEFAULT) ;

    // all of them, also those that are not printed: the largest font makes the height of every line
    for (int style = 0 ; style <= LastStyle ; style++)
    {
      const bool text = style < STYLE_DEFAULT || (style > STYLE_LASTPREDEFINED && style <= STYLE_MAX) ;   // the lexer's

      Set (SCI_STYLESETFORE, SCI_STYLEGETFORE, style,
           OnPaper ((COLORREF) Edit.Send (SCI_STYLEGETFORE, style), (COLORREF) Edit.Send (SCI_STYLEGETBACK, style))) ;
      if (What.PointSize != 0)
        Set (SCI_STYLESETSIZEFRACTIONAL, SCI_STYLEGETSIZEFRACTIONAL, style, (sptr_t) What.PointSize * SC_FONT_SIZE_MULTIPLIER) ;
      if (!text || (What.Flags & CODEMAX_PRINT_RICHFONTS) == 0)
      {
        Set (SCI_STYLESETWEIGHT, SCI_STYLEGETWEIGHT, style, weight) ;
        Set (SCI_STYLESETITALIC, SCI_STYLEGETITALIC, style, italic) ;
        Set (SCI_STYLESETUNDERLINE, SCI_STYLEGETUNDERLINE, style, 0) ;
      }
    }
    for (int marker = 0 ; marker <= MARKER_MAX ; marker++)
      Set (SCI_MARKERDEFINE, SCI_MARKERSYMBOLDEFINED, marker, SC_MARK_EMPTY) ;
    for (int indicator = 0 ; indicator <= INDICATOR_MAX ; indicator++)
      Set (SCI_INDICSETSTYLE, SCI_INDICGETSTYLE, indicator, INDIC_HIDDEN) ;
    Set (SCI_EOLANNOTATIONSETVISIBLE, SCI_EOLANNOTATIONGETVISIBLE, EOLANNOTATION_HIDDEN) ;
    Set (SCI_SETVIEWWS, SCI_GETVIEWWS, SCWS_INVISIBLE) ;
    Set (SCI_SETVIEWEOL, SCI_GETVIEWEOL, 0) ;
  }

  // (the reason why a page could not be printed is still wanted)
  ~PrintLook ()
  {
    const DWORD error = GetLastError () ;

    for (const Step &step : Before)
      Edit.Send (step.Message, step.First, step.Second) ;
    SetLastError (error) ;
  }

private:
  struct Step { UINT Message ; uptr_t First ; sptr_t Second ; } ;

  // a setting of one of several styles, markers or indicators
  void Set (UINT Message, UINT Ask, int Which, sptr_t Value)
  {
    const sptr_t before = Edit.Send (Ask, Which) ;

    if (before == Value)
      return ;
    Before.push_back ({ Message, (uptr_t) Which, before }) ;
    Edit.Send (Message, Which, Value) ;
  }

  // a setting of the whole window
  void Set (UINT Message, UINT Ask, int Value)
  {
    Before.push_back ({ Message, (uptr_t) Edit.Send (Ask), 0 }) ;
    Edit.Send (Message, Value) ;
  }

  CScintilla        &Edit ;
  std::vector<Step> Before ;
} ;

// Where things go on the paper: all within the margins (Body), what is between the head and the foot (Box), and the text inside the border.
struct PrintPlaces
{
  PrintPlaces (const CodemaxPrintEx &What, const PrintPaper &Paper)
  {
    const RECT &margin = What.Margin ;
    const RECT inner = { Paper.Sheet.left + MulDiv (margin.left, Paper.DpiX, 1000), Paper.Sheet.top + MulDiv (margin.top, Paper.DpiY, 1000),
                         Paper.Sheet.right - MulDiv (margin.right, Paper.DpiX, 1000), Paper.Sheet.bottom - MulDiv (margin.bottom, Paper.DpiY, 1000) } ;
    IntersectRect (&Body, &inner, &Paper.Reach) ;   // (what the printer cannot reach it leaves out, and says nothing; empty if they do not meet)
    LineHeight = MulDiv (12, Paper.DpiY, 72) ;
    Border = (What.Flags & CODEMAX_PRINT_BORDERTHICK) != 0 ? MulDiv (2, Paper.DpiX, 72) :
             (What.Flags & CODEMAX_PRINT_BORDERTHIN) != 0 ? max (1, MulDiv (1, Paper.DpiX, 144)) : 0 ;
    Box = Body ;
    if ((What.Flags & (CODEMAX_PRINT_FILENAME | CODEMAX_PRINT_DATETIME)) != 0)
      Box.top += LineHeight * 3 / 2 ;
    if ((What.Flags & CODEMAX_PRINT_PAGENUMS) != 0)
      Box.bottom -= LineHeight * 3 / 2 ;
    Text = Box ;
    if (Border != 0)
      InflateRect (&Text, -Border - LineHeight / 2, -Border - LineHeight / 2) ;
  }

  // the text from First to Last there, as Scintilla is told of it
  Sci_RangeToFormatFull Range (const CodemaxPrintEx &What, const PrintPaper &Paper, Sci_Position First, Sci_Position Last) const
  {
    Sci_RangeToFormatFull range ;

    range.hdc = range.hdcTarget = What.DC ;
    range.rc.left = Text.left ;
    range.rc.top = Text.top ;
    range.rc.right = Text.right ;
    range.rc.bottom = Text.bottom ;
    range.rcPage.left = Paper.Sheet.left ;
    range.rcPage.top = Paper.Sheet.top ;
    range.rcPage.right = Paper.Sheet.right ;
    range.rcPage.bottom = Paper.Sheet.bottom ;
    range.chrg.cpMin = First ;
    range.chrg.cpMax = Last ;
    return (range) ;
  }

  RECT        Body ;
  RECT        Box ;
  RECT        Text ;
  int         LineHeight ;                          // of the head and the foot
  int         Border ;
} ;

}

bool CScintilla::HasRoomToPrint (const CodemaxPrintEx &What, const PrintPaper &Paper)
{
  const PrintPlaces at (What, Paper) ;
  const Sci_Position length = Call (SCI_GETLENGTH) ;

  if (length == 0)
    return (true) ;
  if (at.Text.left >= at.Text.right)
    return (false) ;
  PrintLook    look (*this, What, m_ErrorTextStyle + 1) ;
  Sci_RangeToFormatFull range = at.Range (What, Paper, 0, length) ;
  const Sci_Position next = Call (SCI_FORMATRANGEFULL, FALSE, (sptr_t) &range) ;
  Call (SCI_FORMATRANGEFULL, FALSE, 0) ;
  return (next > 0) ;
}

int CScintilla::PrintPages (const CodemaxPrintEx &What, const PrintPaper &Paper, int (WINAPI *Begin) (HDC), int (WINAPI *End) (HDC))
{
  const HDC    hdc = What.DC ;
  const PrintPlaces at (What, Paper) ;
  const RECT   body = at.Body ;
  const RECT   box = at.Box ;
  const int    lineHeight = at.LineHeight ;
  const int    border = at.Border ;
  char         str [64] ;
  int          pages = 0 ;
  DWORD        error = 0 ;
  Sci_Position start = 0 ;
  Sci_Position end = Call (SCI_GETLENGTH) ;
  SYSTEMTIME   now ;

  HFONT font = CreateFont (-MulDiv (9, Paper.DpiY, 72), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, 0, 0, "Arial") ;
  if ((What.Flags & CODEMAX_PRINT_SELECTION) != 0)
  {
    start = Call (SCI_GETSELECTIONSTART) ;
    end = Call (SCI_GETSELECTIONEND) ;
    // (whole lines are printed, but not one that the selection only comes to the beginning of)
    if (end > start && end == Call (SCI_POSITIONFROMLINE, Call (SCI_LINEFROMPOSITION, end)))
      end = Call (SCI_POSITIONBEFORE, end) ;
  }
  Call (SCI_SETPRINTCOLOURMODE, (What.Flags & CODEMAX_PRINT_COLOR) != 0 ? SC_PRINT_COLOURONWHITE : SC_PRINT_BLACKONWHITE) ;
  GetLocalTime (&now) ;
  PrintLook look (*this, What, m_ErrorTextStyle + 1) ;     // Scintilla has one style more than it was asked for

  for (int pageNo = 1 ; start < end ; pageNo++)
  {
    bool printing = (What.Flags & CODEMAX_PRINT_PAGERANGE) == 0 || (pageNo >= (int) What.FirstPage && pageNo <= (int) What.LastPage) ;
    if ((What.Flags & CODEMAX_PRINT_PAGERANGE) != 0 && pageNo > (int) What.LastPage)
      break ;
    if (printing)
    {
      if (Begin (hdc) <= 0)
      {
        pages = -1 ;
        error = GetLastError () ;
        break ;
      }
      HGDIOBJ old = SelectObject (hdc, font) ;
      SetTextColor (hdc, RGB (0, 0, 0)) ;
      SetBkMode (hdc, TRANSPARENT) ;
      SetTextAlign (hdc, TA_LEFT | TA_TOP) ;        // (Scintilla leaves its own behind, after the first page)
      RECT head = body ;
      if ((What.Flags & CODEMAX_PRINT_DATETIME) != 0)
      {
        SIZE size = { 0, 0 } ;
        sprintf (str, "%04d-%02d-%02d %02d:%02d", now.wYear, now.wMonth, now.wDay, now.wHour, now.wMinute) ;
        GetTextExtentPoint32 (hdc, str, (int) strlen (str), &size) ;
        TextOut (hdc, body.right - size.cx, body.top, str, (int) strlen (str)) ;
        head.right -= size.cx + lineHeight ;
      }
      if ((What.Flags & CODEMAX_PRINT_FILENAME) != 0 && What.FileName != NULL)
        DrawText (hdc, What.FileName, -1, &head, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS) ;
      if ((What.Flags & CODEMAX_PRINT_PAGENUMS) != 0)
      {
        RECT foot = { body.left, body.bottom - lineHeight, body.right, body.bottom } ;
        sprintf (str, "Page %d", pageNo) ;
        DrawText (hdc, str, -1, &foot, DT_CENTER | DT_TOP | DT_SINGLELINE | DT_NOCLIP) ;
      }
      if (border != 0)
      {
        const RECT sides [4] = { { box.left, box.top, box.right, box.top + border }, { box.left, box.bottom - border, box.right, box.bottom },
                                 { box.left, box.top, box.left + border, box.bottom }, { box.right - border, box.top, box.right, box.bottom } } ;
        for (const RECT &side : sides)
          FillRect (hdc, &side, (HBRUSH) GetStockObject (BLACK_BRUSH)) ;
      }
      SelectObject (hdc, old) ;
    }
    Sci_RangeToFormatFull fr = at.Range (What, Paper, start, end) ;
    Sci_Position next = Call (SCI_FORMATRANGEFULL, printing, (sptr_t) &fr) ;
    if (printing)
    {
      if (End (hdc) <= 0)
      {
        pages = -1 ;
        error = GetLastError () ;
        break ;
      }
      pages++ ;
    }
    if (next <= start)
      break ;
    start = next ;
  }
  Call (SCI_FORMATRANGEFULL, FALSE, 0) ;           // release Scintilla's print cache
  DeleteObject (font) ;
  if (pages < 0)
    SetLastError (error) ;
  return (pages) ;
}

//------------------------------------------------------------------------------------------------------------------------
// what does not depend on the control: lines and columns as the user counts them, from 1 on

int CCodeMax::GetLineNo (void)
{
  CodemaxRange              range ;

  GetSel (&range, false) ;
  return (++range.End.Line) ;
}

void CCodeMax::SetLineNo (int LineNo)
{
  CodemaxRange              range ;

  if (LineNo == 0)
    LineNo++ ;
  GetSel (&range, false) ;
  SetCaretPos (LineNo, range.Start.Col + 1) ;
}

int CCodeMax::GetColNo (void)
{
  CodemaxRange              range ;

  GetSel (&range, false) ;
  return (++range.End.Col) ;
}

void CCodeMax::SetColNo (int ColNo)
{
  CodemaxRange              range ;

  if (ColNo == 0)
    ColNo++ ;
  GetSel (&range, false) ;
  SetCaretPos (range.Start.Line + 1, ColNo) ;
}

void CCodeMax::GetPosition (CodemaxPos *Position)
{
  CodemaxRange              range ;

  GetSel (&range, false) ;
  *Position = range.End ;
}

//------------------------------------------------------------------------------------------------------------------------
// the language, by the file's name

void CCodeMax::SetLanguageBasedOnFileType (void)
{
  CStdString            ext = GetFileExt (m_Tag.ShortName) ;

  m_Language = tlNone ;
  ext.MakeUpper () ;
  if (ext == "C" || ext == "CPP" || ext == "H" || ext == "HPP"  || ext == "JS")
    m_Language = tlCCpp ;
  else if (ext == "JAVA")
    m_Language = tlJava ;
  else if (ext == "BAS")
    m_Language = tlBasic ;
  else if (ext == "PAS")
    m_Language = tlPascal ;
  else if (ext == "SQL" || ext == "DDL")
    m_Language = tlSQL ;
  else if (ext == "HTML" || ext == "HTM" || ext == "PHP" || ext == "PHP3" || ext == "PHP4"  || ext == "PHP5"  || ext == "ASP")
    m_Language = tlHTML ;
  else if (ext == "SGML" || ext == "XML")
    m_Language = tlSGML ;
  else if (ext == "POV" || ext == "INC" || ext == "MAC" || ext == "MCR" || ext == "MAP")     // .map: the color maps of the woods
    m_Language = tlPOVRay ;
  else if (ext == "INI")
    m_Language = tlINI ;
  SetLanguage (m_Language) ;
}

//------------------------------------------------------------------------------------------------------------------------
// the editor's settings

void CCodeMax::SetupEditor (const EditConfigStruct *ec, bool PropsChange, bool InitCM)
{
  //if (!PropsChange)
  //{
    SetAutoIndent (ec->AutoIndent) ;
    SetTabSize (ec->TabSize) ;
  //}
  SetFontSpec (ec->FontFace, ec->FontSizeCenti, ec->FontWeight, ec->FontItalic) ;
  EnableTabExpand (ec->TabExpand) ;
  EnableColorSyntax (ec->SyntaxHighlighting) ;
  EnableWhitespaceDisplay (ec->WhiteSpaceDisplay) ;
  EnableLeftMargin (ec->LeftMarginVisible) ;
  EnableCaseSensitive (ec->CaseSensitive) ;
  EnableWholeWord (ec->WholeWordEnabled) ;
  EnableDragDrop (ec->DragDropEnabled) ;
  EnableColumnSel (ec->ColumnSelEnabled) ;
  EnableRegExp (ec->RegexpEnabled) ;
  EnableOvertypeCaret (ec->OvertypeCaret) ;
  EnableSelBounds (ec->SelBoundsEnabled) ;
  SetScrollBars (ec->ScrollBars) ;

  SetColors (&ec->Colours) ;
  SetFontStyles (&ec->FontStyles) ;
  SetDisplay (ec->Display) ;                        // [Display]
  if (InitCM)
  {
    RegisterCommand (CMD_NEXT_KEYWORD, "ExpandNextKeyword", "Expands the next keyword in the keyword list") ;
    RegisterCommand (CMD_PREV_KEYWORD, "ExpandPrevKeyword", "Expands the previous keyword in the keyword list") ;
    SetFindReplaceMRUList (ec->FindMRUList, true) ;
    SetFindReplaceMRUList (ec->ReplaceMRUList, false) ;
  }
}

//------------------------------------------------------------------------------------------------------------------------

void CCodeMax::GetConfigFromInstance (EditConfigStruct *ec)
{
  // (the tab size and the auto-indent can be another one for a single file: they are not taken from it)
  ec->SyntaxHighlighting = IsColorSyntaxEnabled () ;
  ec->WhiteSpaceDisplay = IsWhitespaceDisplayEnabled () ;
  ec->TabExpand = IsTabExpandEnabled () ;
  ec->LeftMarginVisible = IsLeftMarginEnabled () ;
  ec->CaseSensitive = IsCaseSensitiveEnabled () ;
  ec->WholeWordEnabled = IsWholeWordEnabled () ;
  ec->DragDropEnabled = IsDragDropEnabled () ;
  ec->ColumnSelEnabled = IsColumnSelEnabled () ;
  ec->RegexpEnabled = IsRegExpEnabled () ;
  ec->OvertypeCaret = IsOvertypeCaretEnabled () ;
  ec->SelBoundsEnabled = IsSelBoundsEnabled () ;
  ec->ScrollBars = GetScrollBars () ;
  GetFontSpec (ec->FontFace, ec->FontSizeCenti, ec->FontWeight, ec->FontItalic) ;
  GetColors (&ec->Colours) ;
  GetFontStyles (&ec->FontStyles) ;
  ec->Display = m_Display ;
  ec->Display.Zoom = (int) Call (SCI_GETZOOM) ;     // Ctrl + mouse wheel changes it in Scintilla itself
}

//------------------------------------------------------------------------------------------------------------------------
// its file, and what stands at a place in the text

bool CCodeMax::AskFileName (EditTagStruct *t)
{
  char                  szFile [1024] = "" ;        // more than a name can have, so that one that is too long comes back
  CStdString            str ;
  CStdString            ext ;
  OPENFILENAME          ofn ;
  EditTagStruct         tag ;

  memset(&tag, 0, sizeof(tag));
  if (t == NULL)
    t = &m_Tag ;
  if (!IsBuiltinName (t->LongName))
    str = GetFilePath (t->LongName) ;
  if (str == "")
    str = InitialDir ;

  ZeroMemory (&ofn, sizeof (OPENFILENAME)) ;
  ofn.lStructSize = sizeof (OPENFILENAME) ;
  if (t->LongName [0] != 0)
    strcpy (szFile, t->ShortName) ;
  ofn.hwndOwner = hMainWindow ;
  ofn.lpstrFile = szFile ;
  ofn.nMaxFile = sizeof (szFile) ;
  ofn.lpstrFilter = "POV-Ray Files (*.pov;*.inc;*.ini;*.mac;*.mcr)\0*.pov;*.inc;*.ini;*.mac;*.mcr\0"
                    "POV-Ray Source (*.pov)\0*.pov\0"
                    "Include Files (*.inc;*.mac;*.mcr)\0*.inc;*.mac;*.mcr\0"
                    "INI files (*.ini)\0*.ini\0"
                    "Text Files (*.txt)\0*.txt\0"
                    "All Files (*.*)\0*.*\0" ;

  ext = GetFileExt (t->ShortName) ;
  ext.MakeUpper () ;
  if (ext == "")
    ofn.nFilterIndex = 1 ;
  else if (ext == "POV")
    ofn.nFilterIndex = 2 ;
  else if (ext == "INC")
    ofn.nFilterIndex = 3 ;
  else if (ext == "INI")
    ofn.nFilterIndex = 4 ;
  else if (ext == "TXT")
    ofn.nFilterIndex = 5 ;
  else
    ofn.nFilterIndex = 6 ;

  ofn.lpstrFileTitle = NULL ;
  ofn.nMaxFileTitle = 0 ;
  ofn.lpstrInitialDir = str ;
  ofn.lpstrDefExt = NULL ;
  ofn.Flags = OFN_PATHMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR | OFN_OVERWRITEPROMPT ;

  // after a No, or a name that cannot be taken, the dialog comes back with the name that was typed
  bool chosen = false ;
  SaveDialogActive = true ;
  while (!chosen && povwin::ChooseSaveName (&ofn))
  {
    std::string name ;
    TSaveName   step = FinishSaveName (szFile, ofn.nFilterIndex, name) ;
    if (step == snTooLong)
    {
      ShowMessage ((NameTooLongText (name.c_str ()) + "\n\nPlease choose a shorter name, or another folder.").c_str (), MB_ICONEXCLAMATION) ;
      str = GetFilePath (szFile) ;                  // the dialog does not open with a path that is too long, but with its two parts
      ofn.lpstrInitialDir = str ;
      strcpy (szFile, GetBaseName (szFile)) ;
      continue ;
    }
    MakeFileNames (&tag, name.c_str ()) ;
    if (_stricmp(tag.LongName, t->LongName) != 0 && FindEditor (tag.LongName) != NULL)
    {
      ShowMessage ("This file is open in another editor tab") ;
      continue ;
    }
    chosen = step == snSave ||
             MessageBox (hMainWindow, (std::string (tag.ShortName) + " already exists.\nDo you want to replace it?").c_str (), "Confirm Save As",
                         MB_YESNO | MB_DEFBUTTON2 | MB_ICONEXCLAMATION) == IDYES ;
  }
  SaveDialogActive = false ;
  if (!chosen)
    return (false) ;
  *t = tag ;
  InitialDir = szFile ;
  if (!ofn.nFileOffset || szFile [ofn.nFileOffset - 1])
    InitialDir = GetFilePath (InitialDir) ;
  return (true) ;
}

//------------------------------------------------------------------------------------------------------------------------

// Writes the text to the file that To names. The first time (Kept is false) what that file has is kept beside it as .bak, if the
// setting asks for it, which Kept says then; if the text cannot be written it comes back. False: it failed. Nobody has been told:
// Why is a text for that.
bool CCodeMax::WriteTo (const EditTagStruct &To, bool &Kept, std::string *Why)
{
  FILETIME              before ;
  FILETIME              now ;

  GetFileTimeFromDisk (To.LongName, before) ;
  const TBackup         backup = CreateBackups && !Kept ? MoveToBackup (To.LongName) : bkNoFile ;
  if (backup == bkReadOnly)
  {
    *Why = "The file is read-only." ;
    return (false) ;
  }
  if (backup == bkFailed)
  {
    *Why = "What it has now cannot be kept as '" + std::string (To.ShortName) + ".bak':\n" + SystemMessage (GetLastError ()) ;
    return (false) ;
  }
  if (backup == bkMoved || backup == bkCopied)
    Kept = true ;
  if (SaveFile (To.LongName, !UndoAfterSave) == CODEMAX_SUCCESS)
    return (true) ;
  *Why = SystemMessage (GetLastError ()) ;
  if (backup == bkMoved && MoveFromBackup (To.LongName))
    Kept = false ;
  // if the attempt has given the file of this text another time, that is not the change of another program
  GetFileTimeFromDisk (To.LongName, now) ;
  if (_stricmp (To.LongName, m_Tag.LongName) == 0 && (now.dwLowDateTime != 0 || now.dwHighDateTime != 0) && CompareFileTime (&before, &now) != 0)
    m_Tag.TimeSaved = now ;
  return (false) ;
}

//------------------------------------------------------------------------------------------------------------------------

// stError: it could not be written, and Why says for what reason; nobody has been told.
TSaveType CCodeMax::SaveEditorFile (std::string *Why)
{
  char                  oldName [_MAX_PATH] ;
  TCITEM                item ;
  EditTagStruct         tag = m_Tag ;

  PutStatusMessage ("") ;
  ClearErrorLine () ;
  strcpy (oldName, m_Tag.LongName) ;
  if (m_Tag.LongName [0] == '\0' || IsBuiltinName (m_Tag.LongName))
    if (!AskFileName (&tag))
      return (stCancel) ;
  if (!WriteTo (tag, m_BackedUp, Why))
    return (stError) ;
  m_SaysNotSaved = false ;
  if (strcmp (tag.LongName, oldName) != 0)
  {
    m_Tag = tag ;
    // a built-in file that has been saved is an ordinary one from now on
    if (IsBuiltinName (oldName))
      SetReadOnly (false) ;
    UnderlayFileNamed () ;
    item.mask = TCIF_TEXT ;
    item.dwState = item.dwStateMask = 0 ;
    item.pszText = tag.ShortName ;
    TabCtrl_SetItem (hTabWindow, m_Index + 1, &item) ;
    if (_stricmp (tag.LongName, oldName) != 0)
    {
      AddToRecent (EncodeFilename(tag.LongName)) ;
      SetLanguageBasedOnFileType () ;
      UpdateRecent () ;

      // pretend the tab has changed so the window caption is updated
      SendMessage (hNotifyWindow, WM_COMMAND, NotifyBase + povwin::NotifyTabChange, GetFlags ()) ;
    }
  }
  UpdateFileTime () ;
  PutStatusMessage ("File saved") ;
  EditConfigFileSaved (m_Tag.LongName) ;            // pvedit-keys.ini and pvedit-macros.ini take effect at once
  return (stSaved) ;
}

//------------------------------------------------------------------------------------------------------------------------

std::string NotSavedText (const char *ShortName, const std::string &Why, bool CanContinue)
{
  return ("'" + std::string (ShortName) + "' has not been saved.\n\n" + Why +
          (CanContinue ? "\n\n\"Continue\" goes on without saving it, \"Cancel\" stops here." : "")) ;
}

TSaveType CCodeMax::TrySave (bool ContinueOption)
{
  int         flags = MB_ICONEXCLAMATION | MB_DEFBUTTON1 ;
  std::string why ;

  switch (SaveEditorFile (&why))
  {
    case stSaved :
         return (stSaved) ;

    case stCancel :
         return (stCancel) ;

    default :
         if (ContinueOption)
           flags |= MB_CANCELTRYCONTINUE ;
         else
           flags |= MB_RETRYCANCEL ;
         switch (MessageBox (hMainWindow, NotSavedText (m_Tag.ShortName, why, ContinueOption).c_str (), "POV-Ray Editor", flags))
         {
           case IDABORT :
           case IDCANCEL :
                return (stCancel) ;

           case IDRETRY :
           case IDTRYAGAIN :
                return (stRetry) ;

           case IDIGNORE :
           case IDCONTINUE :
                return (stContinue) ;
         }
         return (stCancel) ;                        // no answer: the program ends
  }
}

//------------------------------------------------------------------------------------------------------------------------

void CCodeMax::UpdateFileTime (void)
{
  GetFileTimeFromDisk (m_Tag.LongName, m_Tag.TimeSaved) ;
}

//------------------------------------------------------------------------------------------------------------------------

static bool IsWordChar (char c)
{
  return (isalnum ((unsigned char) c) || c == '_') ;
}

static bool IsKeywordChar (char c)
{
  return (IsWordChar (c) || c == '#') ;
}

std::string KeywordAt (const std::string &Line, int Col)
{
  if (Col < 0 || Col > (int) Line.size ())
    return ("") ;

  std::string::const_iterator at = Line.begin () + Col ;
  // immediately after the end of a word: that one
  if (at != Line.begin () && (at == Line.end () || !IsKeywordChar (*at)) && IsKeywordChar (at [-1]))
    at-- ;
  // back to the start of the word, or forward to the next one
  if (at != Line.end () && IsKeywordChar (*at))
    while (at != Line.begin () && IsKeywordChar (at [-1]))
      at-- ;
  else
    at = std::find_if (at, Line.end (), IsKeywordChar) ;
  return (std::string (at, std::find_if_not (at, Line.end (), IsKeywordChar))) ;
}

int WordStartBefore (const std::string &Line, int Col)
{
  int         start = Col ;

  if (Col < 0 || Col > (int) Line.size () || (Col < (int) Line.size () && IsWordChar (Line [Col])))
    return (-1) ;
  while (start > 0 && IsWordChar (Line [start - 1]))
    start-- ;
  return (start < Col ? start : -1) ;
}

CStdString CCodeMax::GetCurrentKeyword (void)
{
  return (KeywordAt (GetLine (GetLineNo ()), GetColNo () - 1)) ;
}

//------------------------------------------------------------------------------------------------------------------------

// The right-click menu for a place in the text (its line and column count from 1; -1: beside the text). The include file
// or the command line that stands there is kept for OpenFileUnderCursorClick.
HMENU CCodeMax::ClickMenu (int Line, int Col)
{
  HMENU                 menu = povwin::ClickMenuNow (CM_CLICKTEXT) ;

  IncludeFilename = LocateIncludeFilename (Line, Col) ;
  CommandLine = IncludeFilename == "" ? LocateCommandLine (Line) : CStdString ("") ;
  if (IncludeFilename != "")
    povwin::SetClickEntry (menu, CM_OPENFILEUNDERCURSOR, true, "&Open \"" + std::string ((LPCSTR) MenuFileName (IncludeFilename)) + "\"") ;
  else if (CommandLine != "")
    povwin::SetClickEntry (menu, CM_OPENFILEUNDERCURSOR, true, "Cop&y \"" + std::string ((LPCSTR) MenuFileName (CommandLine)) + "\" to Command-Line") ;
  else
    povwin::RemoveClickEntries (menu, { CM_OPENFILEUNDERCURSOR }) ;
  return (menu) ;
}

//------------------------------------------------------------------------------------------------------------------------

CStdString CCodeMax::LocateIncludeFilename (int line, int col)
{
  int                   pos ;
  int                   len ;
  CStdString            str = "" ;
  CStdString            name ;

  // N.B. line and col as passed in are 1-based
  if (line <= 0 || col <= 0)
    return (str) ;
  str = GetLine (line) ;
  if ((len = (int) str.length ()) == 0)
    return (str) ;
  col-- ;
  if (col >= len)
    col = len - 1 ;
  if ((pos = str.Find ('"')) >= col)
    col = pos + 1 ;
  for (pos = col ; pos < len ; pos++)
    if (str [pos] == '"')
      break ;
  if (pos >= len)
    return ("") ;
  str = str.Left (pos) ;
  for (pos = pos - 1 ; pos > 0 ; pos--)
    if (str [pos] == '"')
      break ;
  if (pos == 0)
    return ("") ;
  return (str.Mid (pos + 1)) ;
}

//------------------------------------------------------------------------------------------------------------------------

CStdString CCodeMax::LocateCommandLine (int line)
{
  int                   pos ;
  CStdString            str ;
  CStdString            tmpstr ;

  // N.B. line and col as passed in are 1-based
  if (line <= 0)
    return ("") ;
  str = GetLine (line) ;
  if (str.length () < 3)
    return ("") ;
  if ((pos = str.Find ("//")) == -1)
    return ("") ;
  str.Delete (0, pos + 2) ;
  tmpstr = str = str.Trim () ;
  tmpstr.MakeLower () ;
  if ((pos = tmpstr.Find ("cmd:")) != -1)
  {
    str.Delete (0, pos + 4) ;
    return (str.Trim ()) ;
  }
  if (str [0] != '+' && str [0] != '-')
    return ("") ;
  if (!isalpha (str [1]))
    return ("") ;
  return (str) ;
}
