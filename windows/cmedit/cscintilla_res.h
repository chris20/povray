// resource ids for the CScintilla find/replace dialog; free in cmedit/resource.h (_APS_NEXT_CONTROL_VALUE 1050)
#define IDD_SCIFIND                     1600
#define IDC_SCIFIND_WHAT                1601
#define IDC_SCIFIND_WITHLABEL           1602
#define IDC_SCIFIND_WITH                1603
#define IDC_SCIFIND_CASE                1604
#define IDC_SCIFIND_WORD                1605
#define IDC_SCIFIND_REGEXP              1606
#define IDC_SCIFIND_REPLACE             1607
#define IDC_SCIFIND_REPLACEALL          1608

// key bindings and macros (commands 4000-4029, dialogs and controls 1620-1649)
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

// strings: the status-line help of the file tab's context menu (in its order) and of the Window menu's Messages entry
#define IDS_TABMENU_FOLDER              1690
#define IDS_TABMENU_COPYNAME            1691
#define IDS_TABMENU_SAVE                1692
#define IDS_TABMENU_CLOSE               1693
#define IDS_TABMENU_CLOSEOTHERS         1694
#define IDS_TABMENU_LEFT                1695
#define IDS_TABMENU_RIGHT               1696
#define IDS_WINDOW_MESSAGES             1697

#define IDD_SAVEMACRO                   1640
#define IDC_SAVEMACRO_SLOT              1641
#define IDC_SAVEMACRO_NAME              1642
#define IDC_SAVEMACRO_STEPS             1643

// display toggles, zoom and folding (commands 4040-4089; dialog ids 1670-1699 unused)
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

// tab commands (4090-4099) and controls (1700-1709)
#define CM_MULTILINETABS                4090
#define IDC_KEYS_WINDOWSKEYS            1700

// edit commands (4100-4189, editcmds.cpp) and the Options dialog (dialogs and controls 1710-1899,
// options.cpp). Every new menu command is a row of the command table (keymap.cpp).
#define CM_LINEDUPLICATE                4100
#define CM_LINEDELETE                   4101
#define CM_LINEMOVEUP                   4102
#define CM_LINEMOVEDOWN                 4103
#define CM_LINETRANSPOSE                4104
#define CM_LINEJOIN                     4105
#define CM_LINEBLANKABOVE               4106
#define CM_LINEBLANKBELOW               4107
#define CM_LINESORTASC                  4108
#define CM_LINESORTDESC                 4109
#define CM_LINEDEDUP                    4110
#define CM_LINEREMOVEBLANK              4111
#define CM_LINETRIMTRAILING             4112
#define CM_TITLECASE                    4113
#define CM_INVERTCASE                   4114
#define CM_COMMENTTOGGLE                4115
#define CM_COMMENTBLOCK                 4116
#define CM_UNCOMMENT                    4117
#define CM_SELECTWORD                   4118
#define CM_SELECTLINE                   4119
#define CM_SELECTTOBRACE                4120
#define CM_SELECTBLOCK                  4121
#define CM_FINDPREVIOUS                 4122
#define CM_FINDWORDNEXT                 4123
#define CM_FINDWORDPREV                 4124
#define CM_MARKALL                      4125
#define CM_CLEARMARKS                   4126
#define CM_TOGGLEFOLD                   4127
#define CM_FOLDLEVEL1                   4128
#define CM_FOLDLEVEL2                   4129
#define CM_FOLDLEVEL3                   4130
#define CM_INSERTDATETIME               4131
#define CM_INSERTFILENAME               4132
#define CM_INSERTFILEPATH               4133
#define CM_EOLCRLF                      4134
#define CM_EOLLF                        4135
#define CM_SYNTAXHIGHLIGHT              4136
#define CM_BOOKMARKMARGIN               4137
#define CM_PREFERENCESDIALOG            4190    // Edit > Preferences: the Preferences dialog on the page shown last
#define CM_FIRSTEDITCMD                 CM_LINEDUPLICATE
#define CM_LASTEDITCMD                  CM_BOOKMARKMARGIN

#define IDD_OPTIONS                     1710
#define IDC_OPT_PAGES                   1711
#define IDC_OPT_FRAME                   1712
#define IDC_OPT_RESTORE                 1713
#define IDC_OPT_TITLE                   1714
#define IDD_OPTPAGE_GENERAL             1720
#define IDD_OPTPAGE_EDITING             1721
#define IDD_OPTPAGE_DISPLAY             1722
#define IDD_OPTPAGE_COLOURS             1723
#define IDD_OPTPAGE_KEYS                1724
#define IDD_OPTPAGE_MACROS              1725
#define IDD_OPTPAGE_PRINT               1726
#define IDD_OPTPAGE_FILES               1727
#define IDD_OPTPAGE_MESSAGES            1728
// General
#define IDC_OPT_AUTORELOAD              1730
#define IDC_OPT_AUTOSAVE                1731
#define IDC_OPT_AUTOSAVESPIN            1732
#define IDC_OPT_BACKUPS                 1733
#define IDC_OPT_UNDOAFTERSAVE           1734
#define IDC_OPT_PARSEMESSAGES           1735
#define IDC_OPT_ERRORFILE               1736
#define IDC_OPT_PANEHEIGHT              1737
#define IDC_OPT_PANEHEIGHTSPIN          1738
#define IDC_OPT_CLEARHISTORY            1739
// Editing
#define IDC_OPT_TABSIZE                 1740
#define IDC_OPT_TABSIZESPIN             1741
#define IDC_OPT_TABEXPAND               1742
#define IDC_OPT_AUTOINDENT              1743
#define IDC_OPT_BEYONDEOL               1744
#define IDC_OPT_CONSTRAIN               1745
#define IDC_OPT_OVERTYPECARET           1746
#define IDC_OPT_COLUMNSEL               1747
#define IDC_OPT_DRAGDROP                1748
#define IDC_OPT_TABKEYWORD              1749
#define IDC_OPT_WORDWRAP                1750
#define IDC_OPT_DECLAREDNAMES           1751
#define IDC_OPT_REGEXSYNTAX             1752
#define IDC_OPT_FINDCASE                1753
#define IDC_OPT_FINDWORD                1754
#define IDC_OPT_FINDREGEXP              1755
// Display
#define IDC_OPT_LINENUMBERS             1760
#define IDC_OPT_FOLDMARGIN              1761
#define IDC_OPT_BOOKMARKMARGIN          1762
#define IDC_OPT_CHANGEHISTORY           1763
#define IDC_OPT_CURRENTLINE             1764
#define IDC_OPT_INDENTGUIDES            1765
#define IDC_OPT_OCCURRENCES             1766
#define IDC_OPT_BRACES                  1767
#define IDC_OPT_ERRORTEXT               1768
#define IDC_OPT_WHITESPACE              1769
#define IDC_OPT_LINEENDS                1770
#define IDC_OPT_SYNTAX                  1771
#define IDC_OPT_ZOOM                    1772
#define IDC_OPT_ZOOMSPIN                1773
#define IDC_OPT_TECHNOLOGY              1774
#define IDC_OPT_SCROLLBARS              1775
#define IDC_OPT_MULTILINETABS           1776
// Fonts and Colors
#define IDC_OPT_FONTTEXT                1780
#define IDC_OPT_FONT                    1781
#define IDC_OPT_COLOURLIST              1782
#define IDC_OPT_COLOURCHANGE            1783
#define IDC_OPT_COLOURDEFAULT           1784
#define IDC_OPT_STYLE                   1785
#define IDC_OPT_SAMPLE                  1786
#define IDC_OPT_BLACKONWHITE            1787
#define IDC_OPT_WHITEONBLACK            1788
#define IDC_OPT_COLOURTEXT              1789
// Keyboard (the Key Bindings logic; the controls IDC_KEYS_* above are reused on the page)
#define IDC_KEYS_SETKEY                 1790
// Macros
#define IDC_OPT_MACROLIST               1800
#define IDC_OPT_MACRONAME               1801
#define IDC_OPT_MACRORENAME             1802
#define IDC_OPT_MACRODELETE             1803
#define IDC_OPT_MACROKEY                1804
#define IDC_OPT_MACROPLAY               1805
#define IDC_OPT_MACRONOTE               1806
// Printing
#define IDC_OPT_PRINTSIZE               1810
#define IDC_OPT_PRINTSIZESPIN           1811
#define IDC_OPT_PRINTBORDER             1812
#define IDC_OPT_PRINTCOLOUR             1813
#define IDC_OPT_PRINTFANCY              1814
#define IDC_OPT_PRINTPAGENUMBERS        1815
#define IDC_OPT_PRINTDATETIME           1816
#define IDC_OPT_PRINTFILENAME           1817
#define IDC_OPT_PRINTMARGINS            1818
#define IDC_OPT_PAGESETUP               1819
// Files
#define IDC_OPT_INIPATH                 1830
#define IDC_OPT_OPENINI                 1831
#define IDC_OPT_KEYSPATH                1832
#define IDC_OPT_OPENKEYS                1833
#define IDC_OPT_MACROSPATH              1834
#define IDC_OPT_OPENMACROS              1835
#define IDC_OPT_OPENFOLDER              1836
#define IDC_OPT_INITIALDIR              1837
#define IDC_OPT_FILESNOTE               1838
// Messages (msgoptions.cpp); the rows of the colour table are the pane's kinds of line, then header lines
#define IDC_MSG_FONTTEXT                1840
#define IDC_MSG_FONT                    1841
#define IDC_MSG_EDITORFONT              1842
#define IDC_MSG_WRAP                    1843
#define IDC_MSG_INDENT                  1844
#define IDC_MSG_INDENTSPIN              1845
#define IDC_MSG_MAXLINES                1846
#define IDC_MSG_REMEMBER                1847
#define IDC_MSG_OPENLABEL               1848
#define IDC_MSG_WRAPWIDTH               1849
#define IDC_MSG_WRAPLABEL               1839
#define IDC_MSG_LABEL                   1850    // to 1855
#define IDC_MSG_OWN                     1856    // to 1861
#define IDC_MSG_SWATCH                  1862    // to 1867
#define IDC_MSG_WEIGHT                  1868    // to 1873
#define IDC_MSG_BLOCKFIRST              1874    // the block switches, made at run time
#define IDC_MSG_BLOCKLAST               1899
// Keyboard: the key set list; the first-start question about the key set (keydialog.cpp)
#define IDC_KEYS_SET                    1900
#define IDD_KEYSET                      1901
#define IDC_KEYSET_TEXT                 1902
#define IDC_KEYSET_CLASSIC              1903
#define IDC_KEYSET_STANDARD             1904
#define IDC_KEYSET_SHOW                 1905
#define IDC_KEYSET_LIST                 1906
// the list of the built-in files (builtin.cpp)
#define IDD_BUILTINFILES                2651
#define IDC_BUILTIN_WORDS               2652
#define IDC_BUILTIN_COUNT               2653
#define IDC_BUILTIN_LIST                2654
