// resource ids for the CScintilla find/replace dialog (proposal); free in cmedit/resource.h (_APS_NEXT_CONTROL_VALUE 1050)
#define IDD_SCIFIND                     1600
#define IDC_SCIFIND_WHAT                1601
#define IDC_SCIFIND_WITHLABEL           1602
#define IDC_SCIFIND_WITH                1603
#define IDC_SCIFIND_CASE                1604
#define IDC_SCIFIND_WORD                1605
#define IDC_SCIFIND_REGEXP              1606
#define IDC_SCIFIND_REPLACE             1607
#define IDC_SCIFIND_REPLACEALL          1608

// round 3, coder A: key bindings and macros (commands 4000-4029, dialogs and controls 1620-1649)
#define CM_KEYBINDINGS                  4000
#define CM_PLAYLASTMACRO                4001

#define IDD_KEYBINDINGS                 1620
#define IDC_KEYS_FILTER                 1621
#define IDC_KEYS_LIST                   1622
#define IDC_KEYS_CURRENT                1623
#define IDC_KEYS_REMOVE                 1624
#define IDC_KEYS_RESETONE               1625
#define IDC_KEYS_CAPTURE                1626
#define IDC_KEYS_ASSIGN                 1627
#define IDC_KEYS_CLEAR                  1628
#define IDC_KEYS_STATUS                 1629
#define IDC_KEYS_PROBLEMS               1630
#define IDC_KEYS_RESETALL               1631
#define IDC_KEYS_EDITFILE               1632
#define IDC_KEYS_HELP                   1633

#define IDD_SAVEMACRO                   1640
#define IDC_SAVEMACRO_SLOT              1641
#define IDC_SAVEMACRO_NAME              1642
#define IDC_SAVEMACRO_STEPS             1643

// round 3, coder C: display toggles, zoom and folding (commands 4040-4089; dialog ids 1670-1699 unused)
#define CM_BRACEHIGHLIGHT               4040
#define CM_SHOWERRORTEXT                4041
#define CM_LINENUMBERS                  4042
#define CM_FOLDMARGIN                   4043
#define CM_HIGHLIGHTLINE                4044
#define CM_INDENTGUIDES                 4045
#define CM_WORDWRAP                     4046
#define CM_HIGHLIGHTOCCURRENCES         4047
#define CM_CHANGEHISTORY                4048
#define CM_SHOWLINEENDS                 4049
#define CM_COMPLETEIDENTIFIERS          4050
#define CM_FIRSTDISPLAYTOGGLE           CM_BRACEHIGHLIGHT
#define CM_LASTDISPLAYTOGGLE            CM_COMPLETEIDENTIFIERS
#define CM_ZOOMIN                       4060
#define CM_ZOOMOUT                      4061
#define CM_ZOOMRESET                    4062
#define CM_FOLDALL                      4063
#define CM_UNFOLDALL                    4064
#define CM_TESTERRORLINE                4069    // PROTO-TEST (round 3, C): WM_COMMAND, lParam = 1-based line; a parse error shown on it

// round 4, coder D: tab commands (4090-4099) and controls (1700-1709)
#define CM_MULTILINETABS                4090
#define IDC_KEYS_WINDOWSKEYS            1700
