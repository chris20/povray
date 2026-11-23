//******************************************************************************
///
/// @file windows/cmedit/cscintilla.h
///
/// Drop-in replacement for ccodemax.h: class CScintilla wraps one Scintilla 5.6.9
/// window (Lexilla 5.5.5 lexers), statically linked. PROTOTYPE, 18 Nov 2026.
/// Everything marked "PROTO-STUB:" is a placeholder, not an implementation.
///
/// Design rule: every CCodeMax member that cmedit calls today keeps its name,
/// signature and 1-based line/column convention, so eventhandlers.cpp,
/// menusupport.cpp, settings.cpp and dialogs.cpp compile unchanged.
/// Members with no caller in cmedit are not carried over.
/// Features dropped for 3.8 keep inert members that store their setting, so the
/// registry round-trips unchanged and nothing is lost if the feature returns.
///
//******************************************************************************

#ifndef __CSCINTILLA_H__
#define __CSCINTILLA_H__

#include <string>
#include "Scintilla.h"      // scintilla/include (SCI_*, SCN_*, SCNotification, Scintilla_RegisterClasses)
#include "SciLexer.h"       // lexilla/include (SCLEX_*, SCE_POV_*, SCE_PROPS_*)

struct _EditConfigStruct;

//------------------------------------------------------------------------------
// Values kept from ccodemax.h. Numbers unchanged: several are stored in the
// registry (TLanguage, TAutoIndent, TScrollStyle, CodemaxColors, CodemaxFontStyles)
// or are compared with menu ids (CODEMAX_CMD_*).
//------------------------------------------------------------------------------

#define CODEMAX_SUCCESS                         1
#define CODEMAX_MACRO_LIMIT                     10
#define CODEMAX_MAX_FINDREPLACE_TEXT            100
#define CODEMAX_FIND_REPLACE_MRU_MAX            10
#define CODEMAX_FIND_REPLACE_MRU_BUFF_SIZE      ((CODEMAX_MAX_FINDREPLACE_TEXT + 1) * CODEMAX_FIND_REPLACE_MRU_MAX)
#define CODEMAX_USER_BASE                       1000

// editor command ids still named by eventhandlers.cpp (ExecuteCommand) and
// menusupport.cpp (SetMenuShortcuts); CScintilla::ExecuteCommand maps them
#define CODEMAX_CMD_UPPERCASESELECTION          125
#define CODEMAX_CMD_UNTABIFYSELECTION           126
#define CODEMAX_CMD_UNINDENTSELECTION           127
#define CODEMAX_CMD_UNDO                        129
#define CODEMAX_CMD_TABIFYSELECTION             130
#define CODEMAX_CMD_SELECTALL                   137
#define CODEMAX_CMD_REDO                        139
#define CODEMAX_CMD_PASTE                       140
#define CODEMAX_CMD_LOWERCASESELECTION          147
#define CODEMAX_CMD_INDENTTOPREV                162
#define CODEMAX_CMD_INDENTSELECTION             163
#define CODEMAX_CMD_GOTOMATCHBRACE              166
#define CODEMAX_CMD_GOTOLINE                    168
#define CODEMAX_CMD_FINDREPLACE                 169
#define CODEMAX_CMD_FINDNEXT                    176
#define CODEMAX_CMD_FIND                        178
#define CODEMAX_CMD_TOGGLEWHITESPACEDISPLAY     185
#define CODEMAX_CMD_SETREPEATCOUNT              187
#define CODEMAX_CMD_DELETE                      195
#define CODEMAX_CMD_CUT                         197
#define CODEMAX_CMD_COPY                        198
#define CODEMAX_CMD_BOOKMARKTOGGLE              204
#define CODEMAX_CMD_BOOKMARKPREV                205
#define CODEMAX_CMD_BOOKMARKNEXT                206
#define CODEMAX_CMD_BOOKMARKCLEARALL            207
#define CODEMAX_CMD_BOOKMARKJUMPTOFIRST         208
#define CODEMAX_CMD_BOOKMARKJUMPTOLAST          209
#define CODEMAX_CMD_RECORDMACRO                 213
#define CODEMAX_CMD_PLAYMACRO1                  214
#define CODEMAX_CMD_PLAYMACRO2                  215
#define CODEMAX_CMD_PLAYMACRO3                  216
#define CODEMAX_CMD_PLAYMACRO4                  217
#define CODEMAX_CMD_PLAYMACRO5                  218
#define CODEMAX_CMD_PLAYMACRO6                  219
#define CODEMAX_CMD_PLAYMACRO7                  220
#define CODEMAX_CMD_PLAYMACRO8                  221
#define CODEMAX_CMD_PLAYMACRO9                  222
#define CODEMAX_CMD_PLAYMACRO10                 223
#define CODEMAX_CMD_PROPERTIES                  224

#define CODEMAX_INDENT_OFF                      0
#define CODEMAX_INDENT_SCOPE                    1
#define CODEMAX_INDENT_PREVLINE                 2

#define CODEMAX_FONT_NORMAL                     0
#define CODEMAX_FONT_BOLD                       1
#define CODEMAX_FONT_ITALIC                     2
#define CODEMAX_FONT_BOLDITALIC                 3
#define CODEMAX_FONT_UNDERLINE                  4

#define CODEMAX_PRINT_PROMPTDLG                 0x0000
#define CODEMAX_PRINT_DEFAULTPRN                0x0001
#define CODEMAX_PRINT_HDC                       0x0002
#define CODEMAX_PRINT_RICHFONTS                 0x0004
#define CODEMAX_PRINT_COLOR                     0x0008
#define CODEMAX_PRINT_PAGENUMS                  0x0010
#define CODEMAX_PRINT_DATETIME                  0x0020
#define CODEMAX_PRINT_BORDERTHIN                0x0040
#define CODEMAX_PRINT_BORDERTHICK               0x0080
#define CODEMAX_PRINT_BORDERDOUBLE              0x0100
#define CODEMAX_PRINT_SELECTION                 0x0200
#define CODEMAX_PRINT_FILENAME                  0x0400
#define CODEMAX_PRINT_PAGERANGE                 0x0800

enum TLanguage   { tlNone, tlCCpp, tlBasic, tlJava, tlPascal, tlSQL, tlPOVRay, tlHTML, tlSGML, tlINI };
enum TAutoIndent { taiNone = CODEMAX_INDENT_OFF, taiScope = CODEMAX_INDENT_SCOPE, taiPrevLine = CODEMAX_INDENT_PREVLINE };
enum TScrollStyle { tssNone, tssHorizontal, tssVertical, tssBoth };

// registry blob "FontStyles" (12 bytes) -- layout must not change
typedef struct
{
  BYTE Text, Number, Keyword, Operator, ScopeKeyword, Comment, String;
  BYTE TagText, TagEntity, TagElementName, TagAttributeName, LineNumber;
} CodemaxFontStyles;

// registry blob "Colours" (31 COLORREF = 124 bytes) -- layout must not change
typedef struct
{
  COLORREF WindowBackground, LeftMarginBackground, BookmarkForeground, BookmarkBackground;
  COLORREF TextForeground, TextBackground, NumberForeground, NumberBackground;
  COLORREF KeywordForeground, KeywordBackground, OperatorForeground, OperatorBackground;
  COLORREF ScopeKeywordForeground, ScopeKeywordBackground, CommentForeground, CommentBackground;
  COLORREF StringForeground, StringBackground, TagTextForeground, TagTextBackground;
  COLORREF TagEntityForeground, TagEntityBackground, TagElementNameForeground, TagElementNameBackground;
  COLORREF TagAttributeNameForeground, TagAttributeNameBackground, LineNumberForeground, LineNumberBackground;
  COLORREF HDividerLines, VDividerLines, HighlightedLine;
} CodemaxColors;

typedef enum
{
  stSave, stSaved = stSave, stDiscard, stDiscarded = stDiscard,
  stSaveAll, stDiscardAll, stCancel, stContinue, stRetry, stError
} TSaveType;

typedef struct
{
  char      ShortName [_MAX_PATH];
  char      LongName [_MAX_PATH];
  FILETIME  TimeSaved;
} EditTagStruct;

// 0-based line and 0-based buffer column (byte offset in the line, plus virtual space)
typedef struct { int Line; int Col; } CodemaxPos;
typedef struct { CodemaxPos Start; CodemaxPos End; BOOL ColumnSel; } CodemaxRange;

// one row of the static keymap (replaces CodeMax's user keymap); Modifier1 uses HOTKEYF_*
typedef struct { BYTE Modifier1; UINT VirtKey1; BYTE Modifiers2; UINT VirtKey2; } CodemaxHotkey;

// argument of Print(); filled by PrintClick (eventhandlers.cpp:229-283) exactly as today
typedef struct
{
  HDC     DC;
  DWORD   Flags;
  LPCTSTR FileName;
  DWORD   FirstPage;
  DWORD   LastPage;
  DWORD   PointSize;
  RECT    Margin;           // thousandths of an inch
} CodemaxPrintEx;

//------------------------------------------------------------------------------

class CScintilla
{
public:
  // data members read or written by the rest of cmedit (same names as CCodeMax)
  int                   m_Index;
  int                   m_RMBDownX;
  int                   m_RMBDownY;
  int                   m_RMBDownLine;
  int                   m_RMBDownCol;
  bool                  m_Opened;
  bool                  m_BackedUp;
  bool                  m_LButtonDown;
  HWND                  m_hWnd;
  char                  m_LanguageName [64];
  WNDPROC               m_OldWndProc;
  TLanguage             m_Language;
  EditTagStruct         m_Tag;

  static bool           SaveDialogActive;

  CScintilla (HWND parent);
  ~CScintilla ();

  operator const HWND () const { return this->m_hWnd; }

  // ---- host logic carried over from ccodemax.cpp unchanged --------------------
  void PopupMenuPopup (void);
  CStdString LocateIncludeFilename (int line, int col);
  CStdString LocateCommandLine (int line);
  LRESULT WndProc (UINT message, WPARAM wParam, LPARAM lParam);
  bool IsCodeUpToDate (bool Stale);
  bool AskFileName (EditTagStruct *t = NULL);
  void SetLanguageBasedOnFileType (void);
  void SetupEditor (const struct _EditConfigStruct *ec, bool PropsChange, bool InitCM);
  TSaveType SaveEditorFile (void);
  TSaveType TrySave (bool ContinueOption);
  void UpdateFileTime (void);
  void GetConfigFromInstance (struct _EditConfigStruct *ec);
  CStdString GetCurrentKeyword (void);

  // ---- language / lexer ------------------------------------------------------
  void SetLanguage (TLanguage Language);
  TLanguage GetLanguage (void) { return m_Language; }
  LPCTSTR GetLanguageName (void);
  static void SetKeywordLists (LPCSTR SDLKeywordList, LPCSTR INIKeywordList);

  // ---- files -----------------------------------------------------------------
  LRESULT OpenFile (LPCTSTR File);
  void LoadText (const char *Text) { Call (SCI_SETTEXT, 0, (sptr_t) Text); Call (SCI_EMPTYUNDOBUFFER); Call (SCI_SETSAVEPOINT); }   // one that is built in
  LRESULT SaveFile (LPCTSTR pszFileName, BOOL bClearUndo = TRUE);
  LRESULT InsertFile (LPCTSTR FileName, const CodemaxPos *pPos = NULL);
  bool IsModified (void) { return Call (SCI_GETMODIFY) != 0; }
  void SetReadOnly (bool State) { Call (SCI_SETREADONLY, State); }
  bool IsReadOnly (void) { return Call (SCI_GETREADONLY) != 0; }

  // ---- text ------------------------------------------------------------------
  int GetLineLength (int line);                       // 1-based line, excludes the EOL
  CStdString GetLine (int nLine);                     // 1-based line, without the EOL
  CStdString GetCurrentWord (void);                   // word ending at the caret (completion prefix)
  LRESULT ReplaceText (LPCTSTR pszText, const CodemaxRange *pRange = NULL);

  // ---- caret, selection, scrolling (lines and columns 1-based unless a struct) -
  LRESULT GetSel (CodemaxRange *pRange, BOOL bNormalized = TRUE);
  LRESULT SetSel (const CodemaxRange *pRange, BOOL bMakeVisible = TRUE);
  void SetCaretPos (int Line, int Col);
  LRESULT GetSelFromPoint (int xClient, int yClient, CodemaxPos *pPos);
  int GetLineNo (void);
  void SetLineNo (int LineNo);
  int GetColNo (void);
  void SetColNo (int ColNo);
  void GetPosition (CodemaxPos *Position);
  int GetTopLine (void) { return (int) Call (SCI_DOCLINEFROMVISIBLE, Call (SCI_GETFIRSTVISIBLELINE)) + 1; }
  void SetTopLine (int TopLine) { Call (SCI_SETFIRSTVISIBLELINE, Call (SCI_VISIBLEFROMDOCLINE, TopLine - 1)); }

  // ---- editing commands ------------------------------------------------------
  LRESULT Cut (void) { Call (SCI_CUT); return CODEMAX_SUCCESS; }
  LRESULT Copy (void) { Call (SCI_COPY); return CODEMAX_SUCCESS; }
  LRESULT Paste (void) { Call (SCI_PASTE); return CODEMAX_SUCCESS; }
  void Undo (void) { Call (SCI_UNDO); }
  void Redo (void) { Call (SCI_REDO); }
  bool CanUndo (void) { return Call (SCI_CANUNDO) != 0; }
  bool CanRedo (void) { return Call (SCI_CANREDO) != 0; }
  bool CanCut (void) { return !IsReadOnly () && Call (SCI_GETSELECTIONEMPTY) == 0; }
  bool CanCopy (void) { return Call (SCI_GETSELECTIONEMPTY) == 0; }
  bool CanPaste (void) { return Call (SCI_CANPASTE) != 0; }
  DWORD ExecuteCommand (WORD Command, int Param);     // CODEMAX_CMD_* above -> Scintilla / host code
  void GoToLine (int Line);                           // Line <= 0: ask with ShowEnterValueDialog
  void Find (void);                                   // new find dialog (see integration map)
  void FindNext (void);
  void Replace (void);
  void ShowProperties (void);                         // PROTO-STUB: font chooser only; CodeMax's 4-page property sheet (colours, font styles, tabs, keyboard) has no replacement
  LRESULT Print (CodemaxPrintEx *cmpex);              // SCI_FORMATRANGEFULL page loop (written, never run: needs a printer test)

  // ---- parse-error line ------------------------------------------------------
  void SetErrorLine (int LineNo);                     // 1-based; marker with SC_MARK_BACKGROUND
  void ClearErrorLine (void) { Call (SCI_MARKERDELETEALL, MarkerErrorLine); }

  // ---- view settings (each pushed to Scintilla) -------------------------------
  void SetAutoIndent (TAutoIndent AutoIndent) { m_AutoIndent = AutoIndent; }   // applied on SCN_CHARADDED
  TAutoIndent GetAutoIndent (void) { return m_AutoIndent; }
  int GetTabSize (void) { return (int) Call (SCI_GETTABWIDTH); }
  void SetTabSize (int TabSize) { Call (SCI_SETTABWIDTH, TabSize); Call (SCI_SETINDENT, TabSize); }
  bool IsTabExpandEnabled (void) { return Call (SCI_GETUSETABS) == 0; }
  void EnableTabExpand (bool State) { Call (SCI_SETUSETABS, !State); }
  void EnableColorSyntax (bool State);                // lexer on/off (SCI_SETILEXER)
  bool IsColorSyntaxEnabled (void) { return m_ColourSyntax; }
  void EnableWhitespaceDisplay (bool State) { Call (SCI_SETVIEWWS, State ? SCWS_VISIBLEALWAYS : SCWS_INVISIBLE); }
  bool IsWhitespaceDisplayEnabled (void) { return Call (SCI_GETVIEWWS) != SCWS_INVISIBLE; }
  void EnableLeftMargin (bool State);                 // margin 1 (bookmarks); line numbers stay off
  bool IsLeftMarginEnabled (void) { return m_LeftMargin; }
  bool IsOvertypeMode (void) { return Call (SCI_GETOVERTYPE) != 0; }
  void EnableOvertypeCaret (bool State) { m_OvertypeCaret = State; UpdateCaretStyle (); }
  bool IsOvertypeCaretEnabled (void) { return m_OvertypeCaret; }
  void EnableDragDrop (bool State) { Call (SCI_SETDRAGDROPENABLED, State); }
  bool IsDragDropEnabled (void) { return Call (SCI_GETDRAGDROPENABLED) != 0; }
  void EnableColumnSel (bool State) { m_ColumnSel = State; }   // PROTO-STUB: stored only; Alt+drag column selection is always on
  bool IsColumnSelEnabled (void) { return m_ColumnSel; }
  void EnableSelBounds (bool State) { m_SelBounds = State; UpdateVirtualSpace (); }
  bool IsSelBoundsEnabled (void) { return m_SelBounds; }
  TScrollStyle GetScrollBars (void);
  void SetScrollBars (TScrollStyle style);
  LRESULT SetColors (const CodemaxColors *pColors);   // style table, see integration map
  LRESULT GetColors (CodemaxColors *pColors) { *pColors = m_Colours; return CODEMAX_SUCCESS; }
  LRESULT SetFontStyles (const CodemaxFontStyles *pFontStyles);
  LRESULT GetFontStyles (CodemaxFontStyles *pFontStyles) { *pFontStyles = m_FontStyles; return CODEMAX_SUCCESS; }
  // the font is held in points (hundredths), as pvedit.ini stores it; Scintilla scales it to the window's DPI
  void SetFontSpec (const char *Face, int SizeCenti, int Weight, bool Italic);
  void GetFontSpec (CStdString &Face, int &SizeCenti, int &Weight, bool &Italic) const
    { Face = m_FontFace; SizeCenti = m_FontSizeCenti; Weight = m_FontWeight; Italic = m_FontItalic; }
  void SetFont (HFONT font);                          // a LOGFONT in pixels of this window's DPI -> points
  void SetMarginDpi (int Dpi);                        // pixel sizes this class sets itself (margin 1), B6/B7
  LRESULT SetFontOwnership (BOOL) { return CODEMAX_SUCCESS; }   // Scintilla never owns an HFONT

  // search options: state only, read and written by the find dialog
  void EnableCaseSensitive (bool State) { m_CaseSensitive = State; }
  bool IsCaseSensitiveEnabled (void) { return m_CaseSensitive; }
  void EnablePreserveCase (bool State) { m_PreserveCase = State; }
  bool IsPreserveCaseEnabled (void) { return m_PreserveCase; }
  void EnableWholeWord (bool State) { m_WholeWord = State; }
  bool IsWholeWordEnabled (void) { return m_WholeWord; }
  void EnableRegExp (bool State) { m_RegExp = State; }
  bool IsRegExpEnabled (void) { return m_RegExp; }

  // ---- dropped for 3.8: inert, setting kept so the registry round-trips ---------
  // PROTO-STUB: smooth scrolling, line tooltips, undo limit and split views (H/V splitters) are not implemented
  void EnableSmoothScrolling (bool State) { m_SmoothScrolling = State; }
  bool IsSmoothScrollingEnabled (void) { return m_SmoothScrolling; }
  void EnableLineToolTips (bool State) { m_LineToolTips = State; }
  bool IsLineToolTipsEnabled (void) { return m_LineToolTips; }
  void SetUndoLimit (int UndoLimit) { m_UndoLimit = UndoLimit; }
  int GetUndoLimit (void) { return m_UndoLimit; }
  void EnableGlobalProps (bool) {}
  void EnableHSplitter (bool State) { m_HSplitter = State; }
  void EnableVSplitter (bool State) { m_VSplitter = State; }
  bool IsHSplitterEnabled (void) { return false; }    // greys "Split" menu items (menusupport.cpp:391-392)
  bool IsVSplitterEnabled (void) { return false; }
  int GetHSplitterPos (void) { return 0; }
  int GetVSplitterPos (void) { return 0; }
  void SetHSplitterPos (int) {}
  void SetVSplitterPos (int) {}

  // ---- statics: keymap, MRU, macros, start-up ----------------------------------
  static void Initialise (HINSTANCE hInst);           // replaces CMRegisterControl()
  // round 3: the key map is ActiveKeys (keymap.cpp, pvedit-keys.ini) and macros are in macros.cpp (pvedit-macros.ini);
  // the CodeMax "KeyBindings" and "Macro*" registry blobs are still read and written back untouched (coder B removes them)
  static LRESULT RegisterCommand (WORD, LPCTSTR, LPCTSTR) { return CODEMAX_SUCCESS; }   // commands are in EditCommands
  static int GetHotKeysForCmd (WORD Command, CodemaxHotkey *HotKeys);   // from ActiveKeys, by EditCommand.MenuCmd
  static CStdString GetHotKeyString (CodemaxHotkey &cmHotKey);          // kept verbatim
  static bool TranslateKey (CScintilla *e, UINT vk);  // ActiveKeys -> WM_COMMAND / local action
  static int KeyMapRows (int *Posted, int *Local, int *Assigned);   // counts, for the harness
  // encoding (cscintilla.cpp, before OpenFile)
  static UINT (WINAPI *GetSystemCodePage) (void);     // GetACP; replaced only by the test harness
  static int DocumentCodePage (const std::string *Text);   // SC_CP_UTF8 for a UTF-8 BOM, else the system code page model
  static int SystemCharacterSet (void);               // GDI character set of the system code page
  static LRESULT SetHotKeys (char *) { return CODEMAX_SUCCESS; }        // old blob ignored, left in registry
  static void SetDefaultHotKeys (void) {}
  static int GetHotKeys (char *) { return 0; }        // 0: PutSettings leaves "KeyBindings" untouched
  static LRESULT SetMacro (int, char *) { return 0; }
  static int GetMacro (int, char *) { return 0; }     // CodeMax blob: unused (MacroUpdateMenu greys the items)
  static void SetFindReplaceMRUList (LPCTSTR List, bool IsFind);        // '\n'-separated, newest first
  static CStdString GetFindReplaceMRUList (bool IsFind);
  static void GetConfigFromCommonSettings (struct _EditConfigStruct *ec);   // MRU only; macros left as read
  static LRESULT CALLBACK StaticWndProc (HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam);

  // notification entry point, called from TabWndProc for WM_NOTIFY from m_hWnd
  bool HandleNotify (const SCNotification *scn, LRESULT *result);

  // ---- round 3: key map and macros (keymap.cpp, macros.cpp) --------------------
  sptr_t Send (unsigned int msg, uptr_t w = 0, sptr_t l = 0) const { return m_Fn (m_Ptr, msg, w, l); }
  void InstallKeyMap (void);                          // SCI_CLEARALLCMDKEYS, then SCI_ASSIGNCMDKEY per ActiveKeys entry
  void LocalKeyAction (WORD Action);                  // ID_* commands (keymap.h) that are not one Scintilla message
  bool MacroFind (const std::string &What, int Flags);              // a macro's Find step; false if nothing found
  void MacroReplace (const std::string &What, const std::string &With, int Flags);
  int MacroFlags (void);                              // the search options as mf* bits

  enum { MarkerBookmark = 1, MarkerErrorLine = 2 };

private:
  SciFnDirect           m_Fn;
  sptr_t                m_Ptr;
  TAutoIndent           m_AutoIndent;
  CodemaxColors         m_Colours;
  CodemaxFontStyles     m_FontStyles;
  CStdString            m_FontFace;
  int                   m_FontSizeCenti;              // hundredths of a point
  int                   m_FontWeight;
  bool                  m_FontItalic;
  int                   m_Dpi;                        // DPI for the host's pixel constants (margin 1)
  int                   m_UndoLimit;
  bool                  m_ColourSyntax;
  bool                  m_LeftMargin;
  bool                  m_OvertypeCaret;
  bool                  m_ColumnSel;
  bool                  m_SelBounds;
  bool                  m_CaseSensitive;
  bool                  m_PreserveCase;
  bool                  m_WholeWord;
  bool                  m_RegExp;
  bool                  m_SmoothScrolling;
  bool                  m_LineToolTips;
  bool                  m_HSplitter;
  bool                  m_VSplitter;
  bool                  m_SwallowChar;                // eat the WM_CHAR of a key the subclass consumed
  bool                  m_ReplaceMode;                // find dialog shows the replace controls

  sptr_t Call (unsigned int msg, uptr_t w = 0, sptr_t l = 0) const { return m_Fn (m_Ptr, msg, w, l); }
  Sci_Position PosFromLineCol (int Line0, int Col0, Sci_Position *Virtual = NULL) const;
  void LineColFromPos (Sci_Position Pos, Sci_Position Virtual, CodemaxPos &p) const;
  void ApplyStyles (void);                            // font + colours + font styles for the current lexer
  void UpdateCaretStyle (void);
  void UpdateVirtualSpace (void);
  void AutoIndentChar (int ch);                       // SCN_CHARADDED: '\n' copies indent, '}' outdents (scope mode)
  void ShowCompletion (void);                         // Ctrl+Space: SCI_AUTOCSHOW with the keyword list
  bool TabExpansion (bool Reverse);                   // the Tab key's keyword expansion, recorded once
  void SetMacroFlags (int Flags);
  std::string ToDocument (const std::string &Ansi);   // system code page -> document encoding (UTF-8 documents only)
  std::string FromDocument (const std::string &Text);
  void SelectedLines (Sci_Position &First, Sci_Position &Last);
  void IndentLines (int Direction);
  void ToggleBookmark (void);
  void GotoBookmark (bool Next, bool Wrap, bool Extreme);
  void GotoMatchBrace (void);
  void IndentToPrevious (void);
  void Tabify (bool ToTabs);
  int SearchFlags (void);
  bool SearchNext (bool Reverse);
  bool ReplaceOnce (void);
  int ReplaceAll (void);
  CStdString GetCurrentSelection (void);
  static INT_PTR CALLBACK FindDlgProc (HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam);
};

typedef CScintilla CCodeMax;    // callers keep "CCodeMax *" declarations

#endif
