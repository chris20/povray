//******************************************************************************
///
/// @file windows/cmedit/cscintilla.h
///
/// Class CScintilla: one text in the editor, in a window of the Scintilla control
/// (5.6.9, with the lexers of Lexilla 5.5.5), which is linked into the program.
///
/// The control before it was CodeMax. The names and numbers that the rest of the
/// editor's code used for that one are kept: CCodeMax is another name for this
/// class, and the types and constants are still called Codemax..., CODEMAX_...
/// Lines and columns count from 1 where nothing else is said.
/// A few settings have nothing here that they would change. They are read and
/// written all the same, so that nothing is lost if that returns.
///
//******************************************************************************

#ifndef __CSCINTILLA_H__
#define __CSCINTILLA_H__

#include <string>
#include "Scintilla.h"      // scintilla/include (SCI_*, SCN_*, SCNotification, Scintilla_RegisterClasses)
#include "SciLexer.h"       // lexilla/include (SCLEX_*, SCE_POV_*, SCE_PROPS_*)

struct _EditConfigStruct;

//------------------------------------------------------------------------------
// Numbers that must stay: several are stored with the settings (TLanguage,
// TAutoIndent, TScrollStyle, CodemaxColors, CodemaxFontStyles) or are compared with
// menu ids (CODEMAX_CMD_*).
//------------------------------------------------------------------------------

#define CODEMAX_SUCCESS                         1
#define CODEMAX_MACRO_LIMIT                     10
#define CODEMAX_MAX_FINDREPLACE_TEXT            100
#define CODEMAX_FIND_REPLACE_MRU_MAX            10
#define CODEMAX_FIND_REPLACE_MRU_BUFF_SIZE      ((CODEMAX_MAX_FINDREPLACE_TEXT + 1) * CODEMAX_FIND_REPLACE_MRU_MAX)
#define CODEMAX_USER_BASE                       1000

// the commands that CScintilla::ExecuteCommand takes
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

#define CODEMAX_PRINT_RICHFONTS                 0x0004
#define CODEMAX_PRINT_COLOR                     0x0008
#define CODEMAX_PRINT_PAGENUMS                  0x0010
#define CODEMAX_PRINT_DATETIME                  0x0020
#define CODEMAX_PRINT_BORDERTHIN                0x0040
#define CODEMAX_PRINT_BORDERTHICK               0x0080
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

// for the box after a save that failed; CanContinue: it has the button "Continue", which nobody would understand by itself
std::string NotSavedText (const char *ShortName, const std::string &Why, bool CanContinue = false) ;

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

// what is printed, and how (PrintClick in eventhandlers.cpp)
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

// a sheet of paper in the units of the device context, whose (0, 0) is the first point that the printer can reach. Reach: all of it that it can
typedef struct { int DpiX, DpiY; RECT Sheet, Reach; } PrintPaper;

// the [Display] section of pvedit.ini, held in EditConfigStruct and applied by SetDisplay.
// The defaults (SetDefaultSettings) leave only the brace highlight and the error text on, so a first start looks
// like beta 2.
typedef struct
{
  bool  BraceHighlight ;                // matched braces lit, unmatched ( ) [ ] { } bad-lit
  bool  ShowErrorText ;                 // the parse error's text at the end of the error line
  bool  LineNumbers ;                   // margin 0
  bool  FoldMargin ;                    // margin 2, braces and block comments
  bool  HighlightCurrentLine ;          // translucent band under the caret line
  bool  IndentGuides ;
  bool  WordWrap ;
  bool  HighlightOccurrences ;          // other visible copies of the selected word
  bool  ChangeHistory ;                 // markers for changed lines in margin 1
  bool  ShowLineEnds ;
  bool  CompleteIdentifiers ;           // #declare / #local / #macro names in the Ctrl+Space list
  int   Zoom ;                          // SCI_SETZOOM points, one value for every file
  int   Technology ;                    // 0 GDI, 1 DirectWrite (file only)
  int   RegexSyntax ;                   // 0 basic (Scintilla's own), 1 ECMAScript (C++ <regex>) (file only)
} EditDisplay ;

enum { rsBasic, rsECMAScript } ;

// a regular expression in Scintilla's basic syntax (POSIX mode, as SearchFlags uses it) that Scintilla's compiler
// would refuse; Scintilla reports no status for those (only the C++ <regex> mode sets SC_STATUS_WARN_REGEX), so the
// main errors of RESearch::Compile are checked here. NULL if the pattern looks valid.
const char *BasicRegexProblem (const std::string &Pattern) ;

// words in the text of a line, by a column from 0. Beyond the end of the line, where the caret can stand ("Click Beyond
// EOL"), there is no word.
std::string KeywordAt (const std::string &Line, int Col) ;     // at the column or ending just before it, else the next one
int WordStartBefore (const std::string &Line, int Col) ;       // where the word starts that ends at the column; -1: none

//------------------------------------------------------------------------------

class CScintilla
{
public:
  // data members that the rest of the editor's code reads and writes
  int                   m_Index;
  int                   m_RMBDownX;
  int                   m_RMBDownY;
  int                   m_RMBDownLine;
  int                   m_RMBDownCol;
  bool                  m_Opened;
  bool                  m_BackedUp;
  bool                  m_FileMissing;                // the file could not be read again, and that has been said
  bool                  m_BeingWritten = false;       // another program was just writing the file, so the timer looks at it again
  FILETIME              m_TimeNotSaved;               // of the file as another program had changed it when SaveAllFiles left it alone
  bool                  m_SaysNotSaved = false;       // SaveAllFiles could not write the file, and has said so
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

  // ---- what does not depend on the control -----------------------------------
  HMENU ClickMenu (int Line, int Col);
  CStdString LocateIncludeFilename (int line, int col);
  CStdString LocateCommandLine (int line);
  LRESULT WndProc (UINT message, WPARAM wParam, LPARAM lParam);
  bool AskFileName (EditTagStruct *t = NULL);
  void SetLanguageBasedOnFileType (void);
  void SetupEditor (const struct _EditConfigStruct *ec, bool PropsChange, bool InitCM);
  bool WriteTo (const EditTagStruct &To, bool &Kept, std::string *Why);
  TSaveType SaveEditorFile (std::string *Why);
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
  bool ReloadFile (void);
  bool LoadText (const std::string &text);          // false: there is not enough memory, GetLastError says so
  LRESULT SaveFile (LPCTSTR pszFileName, BOOL bClearUndo = TRUE);
  LRESULT InsertFile (LPCTSTR FileName, const CodemaxPos *pPos = NULL);
  bool IsModified (void) { return Call (SCI_GETMODIFY) != 0; }
  // whether the text is nowhere but here: it has changes that are not saved, or its file was removed
  bool HasUnsavedText (void) { return IsModified () || m_FileMissing; }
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
  // the numbers of the lines that have a bookmark, as "12:40:77"; and to set them: those of before go, and what the text has no line
  // for is passed over
  std::string Bookmarks (void) ;
  void SetBookmarks (const char *Lines) ;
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
  void GoToPlace (int Line, int Col);                 // from 1; what was out of sight comes to the middle of the window
  void Find (void);                                   // new find dialog
  void FindNext (void);
  void Replace (void);
  void ShowProperties (void);                         // the font
  // draws the pages that are asked for; Begin and End start and finish one, as StartPage and EndPage do. How many were
  // printed, or -1 if one of the two failed.
  int PrintPages (const CodemaxPrintEx &What, const PrintPaper &Paper, int (WINAPI *Begin) (HDC), int (WINAPI *End) (HDC));
  // whether a line of the text has room there: margins that were chosen for one sheet can be too wide for another
  bool HasRoomToPrint (const CodemaxPrintEx &What, const PrintPaper &Paper);

  // ---- parse-error line ------------------------------------------------------
  // 1-based; marker with SC_MARK_BACKGROUND, and the message as an end-of-line annotation on that line
  void SetErrorLine (int LineNo, const char *Message = NULL);
  void ClearErrorLine (void);                         // marker and annotation; called on the first edit (save point left)

  // ---- view settings (each pushed to Scintilla) -------------------------------
  void SetAutoIndent (TAutoIndent AutoIndent) { m_AutoIndent = AutoIndent; }   // applied on SCN_CHARADDED
  TAutoIndent GetAutoIndent (void) { return m_AutoIndent; }
  int GetTabSize (void) { return (int) Call (SCI_GETTABWIDTH); }
  void SetTabSize (int TabSize) { Call (SCI_SETTABWIDTH, TabSize); Call (SCI_SETINDENT, TabSize); UnderlayTextMoved (); }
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
  // gates the Alt+Shift+arrow keys (TranslateKey) and SCVS_RECTANGULARSELECTION; Alt+drag with the mouse is
  // Scintilla's own and always on
  void EnableColumnSel (bool State) { m_ColumnSel = State; UpdateVirtualSpace (); }
  bool IsColumnSelEnabled (void) { return m_ColumnSel; }
  void EnableSelBounds (bool State) { m_SelBounds = State; UpdateVirtualSpace (); }
  bool IsSelBoundsEnabled (void) { return m_SelBounds; }
  TScrollStyle GetScrollBars (void);
  void SetScrollBars (TScrollStyle style);
  LRESULT SetColors (const CodemaxColors *pColors);   // style table
  LRESULT GetColors (CodemaxColors *pColors) { *pColors = m_Colours; return CODEMAX_SUCCESS; }
  LRESULT SetFontStyles (const CodemaxFontStyles *pFontStyles);
  LRESULT GetFontStyles (CodemaxFontStyles *pFontStyles) { *pFontStyles = m_FontStyles; return CODEMAX_SUCCESS; }
  // the font is held in points (hundredths), as pvedit.ini stores it; Scintilla scales it to the window's DPI
  void SetFontSpec (const char *Face, int SizeCenti, int Weight, bool Italic);
  void GetFontSpec (CStdString &Face, int &SizeCenti, int &Weight, bool &Italic) const
    { Face = m_FontFace; SizeCenti = m_FontSizeCenti; Weight = m_FontWeight; Italic = m_FontItalic; }
  void SetFont (HFONT font);                          // a LOGFONT in pixels of this window's DPI -> points
  void SetMarginDpi (int Dpi);                        // pixel sizes this class sets itself (margin 1)
  void UnderlayFileNamed (void);                      // m_Tag names the file now (open, Save As, new): the render under
                                                      // the text shows only under a file of its own render
  void UnderlayTextChanged (void);                    // the file's text changed: a picture of it is earlier from now
  void UnderlayTextMoved (void);                      // the end of the text may have moved (text, zoom, font, styles,
                                                      // tab width, word wrap, error text): measured again later
  bool UnderlayTextEdge (int *Edge);                  // where the text ends, for the render under it (display.cpp)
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
  // Not implemented: smooth scrolling, line tooltips, undo limit and split views (H/V splitters) are not implemented
  void EnableSmoothScrolling (bool State) { m_SmoothScrolling = State; }
  bool IsSmoothScrollingEnabled (void) { return m_SmoothScrolling; }
  void EnableLineToolTips (bool State) { m_LineToolTips = State; }
  bool IsLineToolTipsEnabled (void) { return m_LineToolTips; }
  void SetUndoLimit (int UndoLimit) { m_UndoLimit = UndoLimit; }
  int GetUndoLimit (void) { return m_UndoLimit; }
  void EnableGlobalProps (bool) {}
  void EnableHSplitter (bool State) { m_HSplitter = State; }
  void EnableVSplitter (bool State) { m_VSplitter = State; }

  // ---- statics: keymap, MRU, macros, start-up ----------------------------------
  static void Initialise (HINSTANCE hInst);           // registers the window classes of the control
  // the key map is ActiveKeys (keymap.cpp, pvedit-keys.ini) and macros are in macros.cpp (pvedit-macros.ini);
  // the old editor's keys and macros in the registry ("KeyBindings", "Macro*") are left as they are
  static LRESULT RegisterCommand (WORD, LPCTSTR, LPCTSTR) { return CODEMAX_SUCCESS; }   // commands are in EditCommands
  static bool TranslateKey (CScintilla *e, UINT vk);  // ActiveKeys -> WM_COMMAND / local action
  static int KeyMapRows (int *Posted, int *Local, int *Assigned);   // counts, for tests
  // encoding (cscintilla.cpp, before OpenFile)
  static UINT (WINAPI *GetSystemCodePage) (void);     // GetACP; replaced only by tests
  static int DocumentCodePage (const std::string *Text);   // SC_CP_UTF8 for a UTF-8 BOM, else the system code page model
  static int SystemCharacterSet (void);               // GDI character set of the system code page
  static LRESULT SetHotKeys (char *) { return CODEMAX_SUCCESS; }        // old blob ignored, left in registry
  static void SetDefaultHotKeys (void) {}
  static int GetHotKeys (char *) { return 0; }        // 0: PutSettings leaves "KeyBindings" untouched
  static LRESULT SetMacro (int, char *) { return 0; }
  static int GetMacro (int, char *) { return 0; }     // (the old editor's macros are not used)
  static void SetFindReplaceMRUList (LPCTSTR List, bool IsFind);        // '\n'-separated, newest first
  static CStdString GetFindReplaceMRUList (bool IsFind);
  static void GetConfigFromCommonSettings (struct _EditConfigStruct *ec);   // MRU only; macros left as read
  static LRESULT CALLBACK StaticWndProc (HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam);

  // notification entry point, called from TabWndProc for WM_NOTIFY from m_hWnd
  bool HandleNotify (const SCNotification *scn, LRESULT *result);

  // ---- key map and macros (keymap.cpp, macros.cpp) -----------------------------
  sptr_t Send (unsigned int msg, uptr_t w = 0, sptr_t l = 0) const { return m_Fn (m_Ptr, msg, w, l); }
  void InstallKeyMap (void);                          // SCI_CLEARALLCMDKEYS, then SCI_ASSIGNCMDKEY per ActiveKeys entry
  void LocalKeyAction (WORD Action);                  // ID_* commands (keymap.h) that are not one Scintilla message
  bool MacroFind (const std::string &What, int Flags);              // a macro's Find step; false if nothing found
  void MacroReplace (const std::string &What, const std::string &With, int Flags);
  int MacroFlags (void);                              // the search options as mf* bits

  enum { MarkerBookmark = 1, MarkerErrorLine = 2 };

  // ---- display features (display.cpp) ------------------------------------------
  enum { MarginNumbers = 0, MarginSymbols = 1, MarginFold = 2, IndicatorOccurrence = INDICATOR_CONTAINER };
  void SetDisplay (const EditDisplay &d);             // applies every [Display] setting to this editor
  const EditDisplay &GetDisplay (void) const { return m_Display; }
  void UpdateUI (int Updated);                        // SCN_UPDATEUI, every one (scroll-only included)
  void OnZoom (void);                                 // SCN_ZOOM, or the zoom set from another editor
  void FoldAll (bool Expand);
  void ShowLines (Sci_Position From, Sci_Position To);   // unfold so the lines of From..To are visible
  int LineNumberWidth (void);                         // margin 0 width the current settings ask for (0 when off)
  // the last brace pair UpdateUI sent (for tests): positions, -1 when nothing is lit; Bad = SCI_BRACEBADLIGHT
  void LastBrace (Sci_Position &a, Sci_Position &b, bool &Bad) const { a = m_BraceA; b = m_BraceB; Bad = m_BraceBad; }
  int OccurrenceCount (void) const { return m_Occurrences; }
  bool LastSearchInvalid (void) const { return m_SearchInvalid; }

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
  // display features (display.cpp)
  EditDisplay           m_Display;
  int                   m_ErrorTextStyle;             // extended style of the error-text annotation
  int                   m_LineDigits;                 // digits margin 0 was sized for
  Sci_Position          m_BraceA;
  Sci_Position          m_BraceB;
  bool                  m_BraceBad;
  int                   m_Occurrences;
  bool                  m_SearchInvalid;              // the last search failed on an invalid regular expression

  void InitDisplay (void);                            // constructor: margins 0 and 2, fold markers, indicator, styles
  void ResetScrollWidth (void);                       // the scroll bar's range back to the lines in view
  void ApplyDisplayStyles (void);                     // colours of the display features, from the scheme (ApplyStyles)
  void ApplyFoldProperties (void);                    // after every SCI_SETILEXER
  void ApplyChangeHistory (void);                     // only possible with an empty undo buffer
  void UpdateBraces (void);
  void UpdateOccurrences (void);
  void UpdateLineNumberWidth (bool Force);
  std::string DeclaredIdentifiers (void);             // sorted, space-separated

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

typedef CScintilla CCodeMax;    // its name in the rest of the editor's code

// display.cpp: the display's switches, the zoom and the fold commands
bool DisplayCommand (WORD Id);                        // HandleCommand: CM_* 4040-4069; false if not one of them
void DisplayUpdateMenu (void);                        // SetMenuState: the ticks of the switches
void DisplayZoomChanged (void);                       // SCN_ZOOM from the current editor

#endif
