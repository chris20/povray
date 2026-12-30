//******************************************************************************
///
/// @file windows/pvcommands.cpp
///
/// The one table of the program's commands, and the menus made from it (see
/// pvcommands.h).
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

#include "pvcommands.h"
#include "resource.h"

#include <iterator>

namespace povwin
{

// ---- the menu bar ----------------------------------------------------------------------------------------------------
//
// level, kind, number, text, sentence, words. The text of a list is shown, gray, while it has no entries; its sentence is
// that of its entries.

static const std::vector<MenuRow> BarTable =
{
  { 0, mrMenu,    CM_MENUFILE,                "&File", "Opens, saves, prints and closes files." },
  { 1, mrEntry,   CM_NEWFILE,                 "&New", "Opens an empty file in a new tab.", "create blank untitled" },
  { 1, mrEntry,   CM_OPENFILE,                "&Open ...", "Opens a scene, an include file or an INI file in a tab.", "load file scene" },
  { 1, mrEntry,   CM_OPENPICTURE,             "Open P&icture ...", "Shows a picture file (OpenEXR, Radiance HDR or PNG) in a window of its own, with its bright lights if the screen can show them.", "open image view viewer exr hdr png photo" },
  { 1, mrEntry,   CM_SAMPLESCENE,             "Open Sa&mple Scene ...", "Opens one of the scenes that came with POV-Ray.", "examples example demo sample scenes folder" },
  { 1, mrEntry,   CM_OPENBUILTINFILE,         "Open &Built-in Include File ...",
    "Shows one of the include files that are built into the program, such as colors.inc.", "standard inc library colors.inc textures.inc" },
  { 1, mrLine },
  { 1, mrEntry,   CM_SAVE,                    "&Save", "Saves this file.", "store write" },
  { 1, mrEntry,   CM_SAVEAS,                  "Save &As ...", "Saves this file under another name or in another folder.", "rename copy store" },
  { 1, mrEntry,   CM_SAVEALL,                 "Sa&ve All", "Saves every open file that has changed.", "store" },
  { 1, mrTick,    CM_UNIXLINEENDS,            "&Unix Line Ends in This File", "With the tick the lines of this file end as on Linux and macOS (LF), without it as on Windows (CR LF).", "line endings linux lf crlf eol mac windows" },
  { 1, mrLine },
  { 1, mrEntry,   CM_CLOSECURRENTFILE,        "&Close", "Closes this file. Asks first if it has changed.", "tab" },
  { 1, mrEntry,   CM_CLOSEALLFILES,           "Close A&ll", "Closes all open files. Asks first about those that have changed.", "tabs" },
  { 1, mrLine },
  { 1, mrEntry,   CM_PRINT,                   "&Print ...", "Prints this file or a part of it.", "printer paper" },
  { 1, mrEntry,   CM_PAGESETUP,               "Pa&ge Setup ...", "Sets the paper, the margins and what is printed at the edge of the page.", "printer paper margins border page numbers" },
  { 1, mrLine },
  { 1, mrEntry,   CM_SHOWFILEINFOLDER,        "Show This &File in Folder", "Opens the folder of this file, with the file selected.", "open folder containing explorer location" },
  { 1, mrEntry,   CM_SHOWLASTPICTURE,         "Show Last Pictu&re in Folder", "Opens the folder with the picture that was rendered last, with the picture selected.", "open folder image folder output find where saved png mail send" },
  { 1, mrEntry,   CM_COPYFILEPATH,            "Copy Pat&h of This File", "Puts the full path of this file on the clipboard.", "filename clipboard" },
  { 1, mrLine },
  { 1, mrList,    CM_LISTRECENT,              "(no recent files)", "Opens this file again at the place where you left it.", "recent files history last yesterday" },
  { 1, mrMenu,    CM_MENUOLDERFILES,          "Ol&der Files", "Files that you had open longer ago." },
  { 2, mrList,    CM_LISTOLDER,               "(no older files)", "Opens a file that you had open longer ago.", "recent files history" },
  { 1, mrLine },
  { 1, mrEntry,   CM_EXIT,                    "E&xit", "Ends the program. Asks first about files that have changed.", "quit close" },

  { 0, mrMenu,    CM_MENUEDIT,                "&Edit", "Changes the text of this file." },
  { 1, mrEntry,   CM_UNDO,                    "&Undo", "Takes back the last change.", "back" },
  { 1, mrEntry,   CM_REDO,                    "&Redo", "Makes the change again that you have taken back.", "again" },
  { 1, mrLine },
  { 1, mrEntry,   CM_CUT,                     "Cu&t", "Moves the selected text to the clipboard.", "clipboard" },
  { 1, mrEntry,   CM_COPY,                    "&Copy", "Copies the selected text to the clipboard.", "clipboard" },
  { 1, mrEntry,   CM_PASTE,                   "&Paste", "Inserts the text from the clipboard.", "clipboard" },
  { 1, mrEntry,   CM_DELETE,                  "&Delete", "Deletes the selected text.", "remove erase" },
  { 1, mrLine },
  { 1, mrEntry,   CM_SELECTALL,               "Select &All", "Selects the whole text.", "mark everything" },
  { 1, mrMenu,    CM_MENUSELECT,              "&Select", "Selects a word, a line or a block." },
  { 2, mrEntry,   CM_SELECTWORD,              "&Word", "Selects the word at the caret.", "mark" },
  { 2, mrEntry,   CM_SELECTLINE,              "&Line", "Selects the text of the line.", "mark" },
  { 2, mrEntry,   CM_SELECTTOBRACE,           "To &Matching Brace", "Selects from the brace at the caret to its partner.", "bracket mark" },
  { 2, mrEntry,   CM_SELECTBLOCK,             "Enclosing { } &Block", "Selects the { } block around the caret. Once more: the block around that one.", "braces brackets mark" },
  { 1, mrLine },
  { 1, mrMenu,    CM_MENUCOMMENT,             "Co&mment", "Switches lines of the scene off and on again." },
  { 2, mrEntry,   CM_COMMENTTOGGLE,           "Comment or &Uncomment Lines", "Puts // in front of the selected lines, so that they are skipped, or takes it away again.", "comment out switch off disable toggle" },
  { 2, mrEntry,   CM_COMMENTBLOCK,            "Comment as &Block", "Puts /* and */ around the selection, so that it is skipped.", "comment out" },
  { 2, mrEntry,   CM_UNCOMMENT,               "&Remove Comment", "Takes the comment marks away from the selection.", "uncomment" },
  { 1, mrMenu,    CM_MENULINES,               "&Lines", "Repeats, moves, joins, sorts and removes lines." },
  { 2, mrEntry,   CM_LINEDUPLICATE,           "&Duplicate Line or Selection", "Repeats the line, or the selection, once more below.", "copy line double" },
  { 2, mrEntry,   CM_LINEDELETE,              "D&elete Line", "Deletes the line.", "remove" },
  { 2, mrEntry,   CM_LINEMOVEUP,              "Move &Up", "Moves the line, or the selected lines, up by one.", "move line order swap" },
  { 2, mrEntry,   CM_LINEMOVEDOWN,            "Move D&own", "Moves the line, or the selected lines, down by one.", "move line order swap" },
  { 2, mrEntry,   CM_LINETRANSPOSE,           "S&wap with the Line Above", "Exchanges the line with the one above.", "exchange transpose order" },
  { 2, mrEntry,   CM_LINEJOIN,                "&Join Lines", "Joins the line with the next one.", "merge" },
  { 2, mrLine },
  { 2, mrEntry,   CM_LINEBLANKABOVE,          "Insert Blank Line &Above", "Inserts an empty line above this one.", "new line" },
  { 2, mrEntry,   CM_LINEBLANKBELOW,          "Insert Blank Line &Below", "Inserts an empty line below this one.", "new line" },
  { 2, mrLine },
  { 2, mrEntry,   CM_LINESORTASC,             "&Sort A to Z", "Sorts the selected lines, or all of them, from A to Z.", "order alphabetical" },
  { 2, mrEntry,   CM_LINESORTDESC,            "Sort &Z to A", "Sorts the selected lines, or all of them, from Z to A.", "order alphabetical" },
  { 2, mrLine },
  { 2, mrEntry,   CM_LINEDEDUP,               "&Remove Duplicate Lines", "Removes lines that are there more than once. The first one stays.", "duplicates double" },
  { 2, mrEntry,   CM_LINEREMOVEBLANK,         "Remove Blan&k Lines", "Removes empty lines.", "blank" },
  { 2, mrEntry,   CM_LINETRIMTRAILING,        "Remove Spaces at Line E&nds", "Removes spaces and tabs at the ends of the lines.", "trim trailing white space" },
  { 1, mrMenu,    CM_MENUINDENT,              "&Indent and Tabs", "How far lines are moved in, and tabs or spaces in this file." },
  { 2, mrEntry,   CM_INDENTSELECTION,         "&Indent", "Moves the selected lines one step to the right.", "tab shift selection" },
  { 2, mrEntry,   CM_UNDENTSELECTION,         "&Unindent", "Moves the selected lines one step to the left.", "undent outdent shift selection" },
  { 2, mrEntry,   CM_INDENTSELECTIONPREVIOUS, "Indent Like the Words of the Line &Above", "Moves the selected lines to where the words of the line above begin.", "align previous" },
  { 2, mrLine },
  { 2, mrBullet,  CM_INDENTSTYLENONE,         "&No Auto-Indent in This File", "A new line in this file begins at the left edge.", "automatic" },
  { 2, mrBullet,  CM_INDENTSTYLELANGUAGE,     "Auto-Indent by { } &Blocks", "A new line in this file is moved in by the { } blocks around it.", "automatic language scope" },
  { 2, mrBullet,  CM_INDENTSTYLECOPY,         "Auto-Indent &Like the Line Above", "A new line in this file begins where the line above begins.", "automatic previous" },
  { 2, mrLine },
  { 2, mrEntry,   CM_SETTABSIZE,              "Tab &Size of This File ...", "Sets how many columns a tab takes in this file.", "tab width" },
  { 2, mrEntry,   CM_TABSTOSPACES,            "Tabs to S&paces", "Turns the tabs in the selection into spaces.", "convert" },
  { 2, mrEntry,   CM_SPACESTOTABS,            "Spaces to &Tabs", "Turns the spaces in the selection into tabs.", "convert" },
  { 1, mrMenu,    CM_MENUCASE,                "C&hange Case", "Changes the selected text to capital or small letters." },
  { 2, mrEntry,   CM_UPPERCASESELECTION,      "&Upper Case", "Writes the selection in capitals.", "uppercase capitals" },
  { 2, mrEntry,   CM_LOWERCASESELECTION,      "&Lower Case", "Writes the selection in small letters.", "lowercase small" },
  { 2, mrEntry,   CM_TITLECASE,               "&Title Case", "Begins each word of the selection with a capital.", "capitals" },
  { 2, mrEntry,   CM_INVERTCASE,              "&Invert Case", "Exchanges capitals and small letters in the selection.", "swap" },

  { 0, mrMenu,    CM_MENUSEARCH,              "Se&arch", "Finds text, and goes to a place in this file." },
  { 1, mrEntry,   CM_FIND,                    "&Find ...", "Looks for a text in this file, or in the messages if you were there last.", "search look for" },
  { 1, mrEntry,   CM_REPLACE,                 "&Replace ...", "Looks for a text and puts another one in its place.", "change substitute" },
  { 1, mrEntry,   CM_FINDNEXT,                "Find &Next", "Goes on to the next place with the text you looked for.", "search again" },
  { 1, mrEntry,   CM_FINDPREVIOUS,            "Find &Previous", "Goes back to the place before with the text you looked for.", "search again" },
  { 1, mrLine },
  { 1, mrEntry,   CM_FINDWORDNEXT,            "Next Occurrence of &Word", "Goes to the next place where the word at the caret stands.", "find word" },
  { 1, mrEntry,   CM_FINDWORDPREV,            "Pre&vious Occurrence of Word", "Goes to the place before where the word at the caret stands.", "find word" },
  { 1, mrEntry,   CM_MARKALL,                 "Mark &All Occurrences", "Marks every place in this file where the word at the caret stands.", "highlight all find all everywhere" },
  { 1, mrEntry,   CM_CLEARMARKS,              "&Clear Marks", "Takes the marks of Mark All Occurrences away.", "highlight" },
  { 1, mrLine },
  { 1, mrEntry,   CM_GOTOLINE,                "&Go to Line ...", "Goes to a line by its number.", "jump line number" },
  { 1, mrEntry,   CM_MATCHBRACE,              "Go to &Matching Brace", "Goes from the brace at the caret to its partner.", "matching bracket jump match" },
  { 1, mrEntry,   CM_OPENFILEUNDERCURSOR,     "Open &Include File at the Caret", "Opens the include file whose name stands at the caret.", "inc cursor" },
  { 1, mrMenu,    CM_MENUBOOKMARKS,           "&Bookmarks", "Marks lines of this file, and goes back to them." },
  { 2, mrEntry,   CM_TOGGLEBOOKMARK,          "&Set or Remove Bookmark", "Marks this line, so that you can come back to it, or takes the mark away again.", "bookmark toggle remember place mark" },
  { 2, mrEntry,   CM_NEXTBOOKMARK,            "&Next", "Goes to the next bookmark.", "jump" },
  { 2, mrEntry,   CM_PREVIOUSBOOKMARK,        "&Previous", "Goes to the bookmark before.", "jump" },
  { 2, mrEntry,   CM_FIRSTBOOKMARK,           "&First", "Goes to the first bookmark of this file.", "jump" },
  { 2, mrEntry,   CM_LASTBOOKMARK,            "&Last", "Goes to the last bookmark of this file.", "jump" },
  { 2, mrEntry,   CM_CLEARALLBOOKMARKS,       "&Remove All", "Takes all bookmarks of this file away.", "clear delete" },

  { 0, mrMenu,    CM_MENUVIEW,                "&View", "What the window shows, and how: messages, picture, zoom, margins, colors." },
  { 1, mrTick,    CM_SHOWMESSAGES,            "&Message Pane", "Shows what the program reports, below your text, or hides it.", "hide messages message window panel output log console" },
  { 1, mrEntry,   CM_CLEARMESSAGES,           "C&lear Messages", "Empties the message pane.", "delete log" },
  { 1, mrEntry,   CM_DUMPPANE,                "Cop&y All Messages", "Copies all messages to the clipboard, for a mail or a bug report.", "log report output" },
  { 1, mrLine },
  { 1, mrTick,    CM_USETOOLBAR,              "&Toolbar", "Shows the row of buttons below the menus, or hides it.", "buttons icons" },
  { 1, mrLine },
  { 1, mrEntry,   CM_UNDERLAYSETTINGS,        "Picture &Behind the Text ...", "Shows the picture behind the text while you write, and sets where it stands and how strong it is.", "render underlay background image transparent faint watermark editor settings" },
  { 1, mrEntry,   CM_RENDERPEEK,              "&Picture in Place of the Text", "Shows the whole picture in place of the text for as long as you hold the key down.", "peek at render show image quick look" },
  { 1, mrEntry,   CM_HDRDISPLAY,              "&HDR Display ...", "Shows lights that are brighter than white on an HDR screen, and sets how bright they may be.", "brightness highlights dazzle limit nits automatic monitor" },
  { 1, mrLine },
  { 1, mrEntry,   CM_ZOOMIN,                  "Zoom &In", "Makes the text of all files larger.", "font size bigger letters text size" },
  { 1, mrEntry,   CM_ZOOMOUT,                 "Zoom &Out", "Makes the text of all files smaller.", "font size letters text size" },
  { 1, mrEntry,   CM_ZOOMRESET,               "&Reset Zoom", "Shows the text in its normal size again.", "font size" },
  { 1, mrLine },
  { 1, mrTick,    CM_WORDWRAP,                "&Word Wrap", "Breaks long lines at the edge of the window, in all files.", "wrap long lines" },
  { 1, mrTick,    CM_LINENUMBERS,             "Line &Numbers", "Shows the number of each line at its left, in all files.", "numbers margin" },
  { 1, mrTick,    CM_SHOWWHITESPACE,          "&Spaces and Tabs", "Shows spaces as dots and tabs as arrows, in all files.", "white space invisible characters" },
  { 1, mrTick,    CM_SHOWLINEENDS,            "Line &Ends", "Shows where the lines end and how, in all files.", "line endings invisible characters eol" },
  { 1, mrTick,    CM_INDENTGUIDES,            "Indentation &Guides", "Shows thin lines for the depth of the blocks, in all files.", "indent" },
  { 1, mrLine },
  { 1, mrMenu,    CM_MENUFOLDING,             "&Folding", "Closes and opens the { } blocks of the text." },
  { 2, mrEntry,   CM_FOLDALL,                 "Fold &All", "Shows only the first line of every { } block.", "collapse hide blocks" },
  { 2, mrEntry,   CM_UNFOLDALL,               "&Unfold All", "Shows all blocks in full again.", "expand" },
  { 2, mrEntry,   CM_TOGGLEFOLD,              "Fold or Unfold &This Block", "Closes the block around the caret, or opens it again.", "collapse expand current toggle" },
  { 2, mrLine },
  { 2, mrEntry,   CM_FOLDLEVEL1,              "Fold to Level &1 (Outermost Blocks)", "Closes the outermost blocks and opens the rest.", "collapse" },
  { 2, mrEntry,   CM_FOLDLEVEL2,              "Fold to Level &2", "Closes the blocks one level further in and opens the rest.", "collapse" },
  { 2, mrEntry,   CM_FOLDLEVEL3,              "Fold to Level &3", "Closes the blocks two levels further in and opens the rest.", "collapse" },
  { 2, mrLine },
  { 2, mrTick,    CM_FOLDMARGIN,              "Fold &Margin", "Shows a margin with a small + or - at every block.", "collapse expand" },
  { 1, mrMenu,    CM_MENUCOLORS,              "&Color Scheme", "The colors of the text." },
  { 2, mrEntry,   CM_BLACKONWHITE,            "&Black on White", "Dark letters on a light ground.", "light theme light mode colors" },
  { 2, mrEntry,   CM_WHITEONBLACK,            "&White on Black", "Light letters on a dark ground.", "dark theme dark mode dark colors night" },
  { 2, mrLine },
  { 2, mrEntry,   CM_CUSTOMCOLOURS,           "&Your Own Colors ...", "Opens the page on which you choose each color yourself.", "custom theme syntax" },

  { 0, mrMenu,    CM_MENUINSERT,              "&Insert", "Puts a ready-made piece of scene text at the caret." },
  { 1, mrList,    CM_LISTINSERT,              "(nothing to insert)", "A ready-made piece of a scene. While you point at one, its picture is shown.", "lamp light sphere box template snippet ready-made object" },
  { 1, mrLine },
  { 1, mrEntry,   CM_INSERTDATETIME,          "&Date and Time", "Writes the date and the time into the text.", "today" },
  { 1, mrEntry,   CM_INSERTFILENAME,          "File &Name", "Writes the name of this file into the text.", "filename" },
  { 1, mrEntry,   CM_INSERTFILEPATH,          "Full &Path of This File", "Writes the full path of this file into the text.", "folder" },
  { 1, mrLine },
  { 1, mrEntry,   CM_EDITINSERTMENU,          "Edit This &Menu", "Opens the folder of this menu, where you can add pieces of your own.", "add own template" },

  { 0, mrMenu,    CM_MENURENDER,              "&Render", "Starts, pauses and stops rendering, and says how the picture is made." },
  { 1, mrEntry,   CM_STARTRENDER,             "&Start Rendering", "Computes the picture of the scene in front.", "start render run compute go" },
  { 1, mrTick,    CM_RENDERSLEEP,             "&Pause Rendering", "Lets the render wait, so that the computer is free for other work. Choose it again to go on.", "pause wait sleep hold" },
  { 1, mrEntry,   CM_STOPRENDER,              "S&top Rendering", "Ends the render. Continue an Unfinished Render can go on with it later.", "stop cancel abort end" },
  { 1, mrEntry,   CM_CONTINUERENDER,          "Contin&ue an Unfinished Render", "Goes on with the picture of the scene in front where it was broken off, by you or by a power cut.", "resume continue broken off crash" },
  { 1, mrLine },
  { 1, mrMenu,    CM_MENUSIZE,                "Size and &Quality", "The size of the picture, and whether its edges are smoothed." },
  { 2, mrList,    CM_LISTSIZES,               "(no sizes)", "Chooses how large the next picture is.", "image size resolution width height" },
  { 2, mrLine },
  { 2, mrTick,    CM_SMOOTHEDGES,             "&Smooth Edges", "Smooths the edges in the picture. The render takes longer.", "anti-aliasing antialiasing aa stairs jagged quality" },
  { 2, mrEntry,   CM_MORESIZES,               "&More ...", "Opens the window for any other size, with all settings of the picture.", "custom own size width height resolution" },
  { 1, mrEntry,   CM_COMMANDLINE,             "Pi&cture Settings ...", "Size, file type, part of the picture, animation and all other options of the next render.", "edit settings render options image size resolution output format file type jpeg png ini command line" },
  { 1, mrEntry,   CM_SELECTAREA,              "Select &Area to Render", "Draw a frame in the render window, and only that part is computed.", "region part of image crop corner" },
  { 1, mrEntry,   CM_ANIMATION,               "A&nimation ...", "Renders many pictures in a row, for a film.", "animation film movie video frames clock" },
  { 1, mrLine },
  { 1, mrEntry,   CM_SOURCEFILE,              "Render Another &File ...", "Renders a scene that is not open in the editor.", "select file" },
  { 1, mrEntry,   CM_FILEQUEUE,               "File Qu&eue ...", "A list of scenes that are rendered one after the other.", "batch several scenes overnight auto render clear" },
  { 1, mrMenu,    CM_MENURENDEREND,           "&When a Render Ends", "What the program does when a picture is finished." },
  { 2, mrBullet,  CM_COMPLETION_NOTHING,      "Do &Nothing", "Nothing more happens when the picture is finished.", "on completion" },
  { 2, mrBullet,  CM_COMPLETION_MESSAGE,      "Show a &Message", "Tells you with a message that the picture is finished.", "on completion notify alert display" },
  { 2, mrBullet,  CM_COMPLETION_EXIT,         "E&xit Program", "Ends the program when the picture is finished.", "on completion exit when done quit close pov-ray" },
  { 2, mrLine },
  { 2, mrTick,    CM_RENDERAUTOCLOSE,         "&Close the Render Window", "Closes the render window by itself when the picture is finished.", "close image auto close hide autoclose" },
  { 2, mrLine },
  { 2, mrEntry,   CM_RENDERSOUNDS,            "&Sounds ...", "Chooses the sounds for a finished picture, for an error and for a render that was stopped.", "sound hear alert beep notify settings" },
  { 1, mrMenu,    CM_MENUPRIORITY,            "Speed and Pr&iority", "How much of the computer's power a render takes." },
  { 2, mrBullet,  CM_RENDERPRIORITY_BACKGROUND,"&Lowest", "The render takes only what no other program needs.", "render priority background cpu usage slow computer" },
  { 2, mrBullet,  CM_RENDERPRIORITY_LOW,      "L&ow", "Other programs come first.", "render priority cpu usage" },
  { 2, mrBullet,  CM_RENDERPRIORITY_NORMAL,   "&Normal", "The render works like other programs.", "render priority cpu usage" },
  { 2, mrBullet,  CM_RENDERPRIORITY_HIGH,     "&High", "The render comes before other programs.", "render priority cpu usage fast" },
  { 2, mrLine },
  { 2, mrEntry,   CM_RENDERTHREADCOUNT,       "Number of &Threads ...", "Sets how many processors the render uses.", "thread count processors cores cpu" },
  { 2, mrLine },
  { 2, mrTick,    CM_PREVENTSLEEP,            "&Keep the Computer Awake", "Keeps the computer from falling asleep while a render runs.", "prevent sleep standby" },

  { 0, mrMenu,    CM_MENUOPTIONS,             "&Options", "The settings of the program, page by page." },
  { 1, mrEntry,   CM_PREFERENCES,             "&Preferences ...", "Everything that can be set in the program, with a search field.", "settings all settings options setup configuration editor" },
  { 1, mrLine },
  { 1, mrEntry,   CM_PREFSGENERAL,            "&General ...", "The start of the program, its window, updates and notices.", "program start window" },
  { 1, mrEntry,   CM_PREFSKEYBOARD,           "&Keyboard ...", "The keys of all commands, and the key sets.", "keyboard shortcuts hotkeys keys key bindings" },
  { 1, mrEntry,   CM_PREFSFILES,              "&Settings Files ...", "The files in which the program keeps its settings.", "ini files backup" },
  { 1, mrLine },
  { 1, mrEntry,   CM_PREFSEDITING,            "&Editing ...", "Tabs and indentation, the caret, keywords, Find and Replace.", "tabs indentation typing" },
  { 1, mrEntry,   CM_PREFSDISPLAY,            "Editor &Display ...", "Line numbers, margins, highlighting, invisible characters and scroll bars of the editor.", "view margins highlighting" },
  { 1, mrEntry,   CM_PREFSCOLORS,             "&Fonts and Colors ...", "The font of the editor, and the color of each kind of word.", "font size theme dark mode syntax colors" },
  { 1, mrEntry,   CM_PREFSSAVING,             "&Opening and Saving ...", "Files changed by other programs, files dropped on the window, automatic saving and backup copies.", "files backup autosave" },
  { 1, mrEntry,   CM_PREFSMACROS,             "&Macros ...", "The saved macros, their names and their keys.", "recordings" },
  { 1, mrEntry,   CM_PREFSPRINTING,           "Pr&inting ...", "How a file looks on paper.", "printer" },
  { 1, mrLine },
  { 1, mrEntry,   CM_PREFSRENDERING,          "&Rendering ...", "Priority, threads, the file queue, and programs that a scene's INI file starts.", "cpu priority threads processors" },
  { 1, mrEntry,   CM_PREFSRENDEREND,          "&When a Render Ends ...", "What happens when a picture is finished, and the sounds.", "on completion sound finished done" },
  { 1, mrEntry,   CM_PREFSRENDERWINDOW,       "Render Wi&ndow ...", "Where the render window opens, whether it stays in front, and bright colors (HDR).", "image position picture window hdr" },
  { 1, mrEntry,   CM_PREFSUNDERLAY,           "Picture &Behind the Text ...", "How the picture stands behind the text, and how strong it is.", "render underlay background image" },
  { 1, mrEntry,   CM_PREFSMESSAGES,           "Mess&ages ...", "When the message pane opens, its font and colors, and which blocks are open.", "message window output log" },
  { 1, mrEntry,   CM_PREFSINCLUDE,            "Inc&lude Folders ...", "The folders in which scenes find include files, pictures and fonts.", "library path search path" },
  { 1, mrEntry,   CM_PREFSPERMISSIONS,        "S&cene Permissions ...", "Which files a scene may read and write, and whether it may start programs or use the camera.", "security file security file access protection restrictions safety" },
  { 1, mrLine },
  { 1, mrEntry,   CM_PREFSTOOLS,              "&Tools and Extensions ...", "The list of tools in the Tools menu, and the extensions.", "plugins add-ons" },

  { 0, mrMenu,    CM_MENUTOOLS,               "&Tools", "Macros, the benchmark, your own list of tools, and extensions." },
  { 1, mrMenu,    CM_MENUMACROS,              "&Macros", "Records what you do in the editor, and plays it again." },
  { 2, mrTick,    CM_RECORDMACRO,             "&Record Macro", "Records what you type until you choose it again. Play Last Recording repeats it.", "record macro learn steps repeat" },
  { 2, mrEntry,   CM_PLAYLASTMACRO,           "Play &Last Recording", "Repeats what was recorded last.", "macro play" },
  { 2, mrLine },
  { 2, mrList,    CM_LISTMACROS,              "(no macros)", "Repeats this saved macro.", "macro play" },
  { 2, mrLine },
  { 2, mrEntry,   CM_SETREPEATCOUNT,          "Repeat &Count ...", "Sets how many times the next macro is repeated.", "macro times" },
  { 2, mrEntry,   CM_MANAGEMACROS,            "&Manage Macros ...", "Opens the page where macros are renamed and deleted and get their keys.", "rename delete recordings" },
  { 1, mrLine },
  { 1, mrEntry,   CM_BENCHMARK,               "&Benchmark (All Processors)", "Measures how fast this computer renders with all its processors.", "speed compare test cpu run" },
  { 1, mrEntry,   CM_BENCHMARKONETHREAD,      "Benchmark (&One Processor)", "Measures how fast one processor of this computer renders.", "speed compare test cpu single run" },
  { 1, mrLine },
  { 1, mrList,    CM_LISTTOOLS,               "(no tools)", "A file or a program of your own choice. The list is kept in pvtools.ini.", "external program tool" },
  { 1, mrEntry,   CM_LOADTOOLMENU,            "&Reload This Menu", "Reads the list of tools again after you have changed it.", "reload tool menu" },
  { 1, mrLine },
  { 1, mrMenu,    CM_MENUEXTENSIONS,          "&Extensions", "The menus of the extensions that are loaded." },
  { 2, mrList,    CM_LISTEXTENSIONS,          "(none loaded)", "A menu of an extension.", "plugins add-ons" },
  { 1, mrEntry,   CM_RENDERINSERT,            "Rebuild the &Insert Menu's Pictures ...", "Renders the sample pictures of the Insert menu once more, larger.", "re-render bitmaps" },

  { 0, mrMenu,    CM_MENUWINDOW,              "&Window", "The render window, and the tabs of the open files." },
  { 1, mrTick,    CM_RENDERWINDOW,            "&Render Window", "Shows the window with the picture, or hides it.", "show image render window redisplay re-display close picture" },
  { 1, mrTick,    CM_RENDERABOVEMAIN,         "&Keep Render Window in Front", "Keeps the picture in view when you click into the main window.", "always on top keep on top above" },
  { 1, mrEntry,   CM_RENDERWINSETTINGS,       "Render Window &Settings ...", "Opens the page of the render window: where it opens, whether it stays in front, bright colors (HDR).", "image position picture window hdr" },
  { 1, mrLine },
  { 1, mrEntry,   CM_NEXTWINDOW,              "&Next Tab", "Goes to the next tab.", "switch file" },
  { 1, mrEntry,   CM_PREVWINDOW,              "&Previous Tab", "Goes to the tab before.", "switch file" },
  { 1, mrEntry,   CM_SHIFTLEFT,               "Move Tab &Left", "Moves this tab one place to the left. You can also drag it with the mouse.", "order" },
  { 1, mrEntry,   CM_SHIFTRIGHT,              "Move Tab Ri&ght", "Moves this tab one place to the right. You can also drag it with the mouse.", "order" },
  { 1, mrEntry,   CM_CLOSEALLBUTTHIS,         "Close All &Other Tabs", "Closes all files but the one in front.", "close others all but this" },
  { 1, mrTick,    CM_MULTILINETABS,           "Tabs in Se&veral Rows", "Shows the tabs in as many rows as they need.", "tabs rows multi-line" },
  { 1, mrLine },
  { 1, mrEntry,   CM_SHOWMAINWINDOW,          "&Minimize to System Tray", "Hides the window. A small icon beside the clock brings it back.", "tray icon notification area taskbar" },
  { 1, mrLine },
  { 1, mrList,    CM_LISTTABS,                "(no tabs)", "Goes to this tab.", "switch file" },

  { 0, mrMenu,    CM_MENUHELP,                "&Help", "Help, what is new, updates and the license." },
  { 1, mrEntry,   CM_CONTEXTHELP,             "&Help on This Word", "Explains the word at the caret.", "keyword context what is isosurface" },
  { 1, mrEntry,   CM_HELPPOVWIN,              "&Program Help", "How to use the program.", "manual documentation pov-ray" },
  { 1, mrEntry,   CM_HELPSCENE,               "&Scene Language Reference", "All words of the scene language, with examples.", "manual documentation sdl keywords" },
  { 1, mrEntry,   CM_FINDCOMMAND,             "&Find a Command or Setting ...", "Type a word and see every command and every setting that has to do with it.", "search command palette" },
  { 1, mrLine },
  { 1, mrEntry,   CM_HELPCHANGES,             "&What's New in This Version", "The list of what has changed.", "changes new release notes news" },
  { 1, mrEntry,   CM_CHECKUPDATENOW,          "Check for &Updates", "Asks povray.org whether there is a newer version. Nothing is downloaded.", "update newer check" },
  { 1, mrEntry,   CM_DEMO,                    "Show a &Demo", "Renders a small scene that shows what the program can do.", "example run" },
  { 1, mrLine },
  { 1, mrEntry,   CM_GOPOVRAYORG,             "Program W&eb Site", "Opens www.povray.org in your browser.", "website homepage internet pov-ray" },
  { 1, mrEntry,   CM_HELPBUGS,                "&Report a Bug", "How to tell the makers about a fault.", "report bug problem error" },
  { 1, mrLine },
  { 1, mrEntry,   CM_POVLEGAL,                "&License", "The license of the program.", "copyright agpl pov-ray" },
  { 1, mrEntry,   CM_HELPABOUT,               "&About Program", "Which version this is and who made it.", "version credits pov-ray" },
} ;

// ---- the right-click menus -------------------------------------------------------------------------------------------
//
// An entry that the bar has too says only what is different here: mostly its letter, because other entries stand beside
// it. At the end the key, for the keys that belong to the render window and not to the key table. The text of "Open" and
// "Go to" names the file, so it is made when the menu opens.

static const std::vector<MenuRow> ClickTable =
{
  { 0, mrMenu,    CM_CLICKTEXT,               "Text" },
  { 1, mrBarMenu, CM_MENUINSERT },
  { 1, mrLine },
  { 1, mrEntry,   CM_CUT },
  { 1, mrEntry,   CM_COPY },
  { 1, mrEntry,   CM_PASTE },
  { 1, mrEntry,   CM_SELECTALL },
  { 1, mrLine },
  { 1, mrEntry,   CM_COMMENTTOGGLE },
  { 1, mrEntry,   CM_LINEDUPLICATE },
  { 1, mrEntry,   CM_TOGGLEBOOKMARK,          "Set or Remove &Bookmark" },
  { 1, mrLine },
  { 1, mrEntry,   CM_OPENFILEUNDERCURSOR,     "&Open \"...\"" },
  { 1, mrEntry,   CM_CONTEXTHELP },
  { 1, mrLine },
  { 1, mrEntry,   CM_UNDERLAYSETTINGS,        "Picture Behi&nd the Text ..." },
  { 1, mrEntry,   CM_RENDERPEEK,              "Pictu&re in Place of the Text" },
  { 1, mrLine },
  { 1, mrEntry,   CM_PROPERTIES,              "&Editing Preferences ...", "The settings for writing text.", "editor" },

  { 0, mrMenu,    CM_CLICKPANE,               "Message pane" },
  { 1, mrEntry,   CM_PANEGOTO,                "&Go to \"...\"", "Opens the file at the line that the message names." },
  { 1, mrEntry,   CM_PANEFOLDER,              "&Show This File in Folder", "Opens the folder of the file that the message names." },
  { 1, mrEntry,   CM_PANENAME,                "Copy File &Name", "Copies the name of the file that the message names." },
  { 1, mrEntry,   CM_PANEPATH,                "Copy Pat&h of This File", "Copies the full path of the file that the message names." },
  { 1, mrLine },
  { 1, mrEntry,   CM_PANECOPY,                "&Copy", "Copies the selected messages." },
  { 1, mrEntry,   CM_PANESELECTALL,           "Select &All", "Selects all messages." },
  { 1, mrEntry,   CM_PANEFIND,                "&Find ...", "Looks for a text in the messages." },
  { 1, mrLine },
  { 1, mrEntry,   CM_PANEFOLDALL,             "F&old All", "Closes every block of messages." },
  { 1, mrEntry,   CM_PANEUNFOLDALL,           "&Unfold All", "Opens every block of messages." },
  { 1, mrLine },
  { 1, mrEntry,   CM_CLEARMESSAGES },
  { 1, mrEntry,   CM_DUMPPANE },
  { 1, mrEntry,   CM_MESSAGEOPTIONS,          "&Preferences for Messages ...", "Font, colors and blocks of the messages.", "pane" },

  { 0, mrMenu,    CM_CLICKTAB,                "Tab of a file" },
  { 1, mrEntry,   CM_SAVE },
  { 1, mrEntry,   CM_CLOSEFILE,               "&Close", "Closes the file of this tab. Asks first if it has changed." },
  { 1, mrEntry,   CM_CLOSEALLBUTTHIS },
  { 1, mrLine },
  { 1, mrEntry,   CM_SHOWFILEINFOLDER },
  { 1, mrEntry,   CM_COPYFILEPATH },
  { 1, mrLine },
  { 1, mrEntry,   CM_SHIFTLEFT },
  { 1, mrEntry,   CM_SHIFTRIGHT,              "Move Tab &Right" },

  { 0, mrMenu,    CM_CLICKRENDER,             "Render window" },
  { 1, mrEntry,   CM_STARTRENDER },
  { 1, mrTick,    CM_RENDERSLEEP },
  { 1, mrEntry,   CM_STOPRENDER },
  { 1, mrLine },
  { 1, mrEntry,   CM_SELECTAREA },
  { 1, mrEntry,   CM_COMMANDLINE,             "Pict&ure Settings ..." },
  { 1, mrLine },
  { 1, mrEntry,   CM_PICTUREZOOMIN,           "Zoom &In", "Shows the picture larger. The wheel with Ctrl does the same.", "", "Ctrl++" },
  { 1, mrEntry,   CM_PICTUREZOOMOUT,          "Zoom &Out", "Shows the picture smaller. The wheel with Ctrl does the same.", "", "Ctrl+-" },
  { 1, mrEntry,   CM_PICTUREACTUALSIZE,       "Actual Si&ze", "Shows each point of the picture as one point of the screen.", "", "Ctrl+0" },
  { 1, mrEntry,   CM_PICTUREFIT,              "Fit to the Scree&n", "Shows the whole picture, as large as the screen allows." },
  { 1, mrLine },
  { 1, mrEntry,   CM_SHOWLASTPICTURE,         "Show &Last Picture in Folder" },
  { 1, mrLine },
  { 1, mrTick,    CM_RENDERABOVEMAIN },
  { 1, mrEntry,   CM_RENDERWINSETTINGS,       "Render Window S&ettings ..." },
  { 1, mrEntry,   CM_RENDERCLOSE,             "&Close", "Closes this window. The picture of a render is kept." },

  { 0, mrMenu,    CM_CLICKPICTURE,            "Picture file" },
  { 1, mrEntry,   CM_OPENPICTURE,             "&Open Picture ..." },
  { 1, mrLine },
  { 1, mrEntry,   CM_PICTUREBRIGHTER,         "&Brighter", "Shows the picture half a stop brighter. The file is not changed.", "", "B" },
  { 1, mrEntry,   CM_PICTUREDARKER,           "&Darker", "Shows the picture half a stop darker. The file is not changed.", "", "D" },
  { 1, mrEntry,   CM_PICTUREEXPOSURE0,        "Brightness as in the &File", "Shows the picture as bright as it is in the file." },
  { 1, mrLine },
  { 1, mrEntry,   CM_PICTUREZOOMIN,           NULL, NULL, NULL, "Ctrl++" },
  { 1, mrEntry,   CM_PICTUREZOOMOUT,          "Zoom Ou&t", NULL, NULL, "Ctrl+-" },
  { 1, mrEntry,   CM_PICTUREACTUALSIZE,       "&Actual Size", NULL, NULL, "Ctrl+0" },
  { 1, mrEntry,   CM_PICTUREFIT,              "Fit to the &Screen" },
  { 1, mrLine },
  { 1, mrEntry,   CM_HDRDISPLAY },
  { 1, mrEntry,   CM_RENDERCLOSE },

  { 0, mrMenu,    CM_CLICKTRAY,               "Icon beside the clock" },
  { 1, mrEntry,   CM_SHOWMAINWINDOW,          "Show &POV-Ray" },
  { 1, mrLine },
  { 1, mrEntry,   CM_STARTRENDER },
  { 1, mrTick,    CM_RENDERSLEEP,             "P&ause Rendering" },
  { 1, mrEntry,   CM_STOPRENDER },
  { 1, mrEntry,   CM_FILEQUEUE,               "File &Queue ..." },
  { 1, mrBarMenu, CM_MENUPRIORITY },
  { 1, mrLine },
  { 1, mrEntry,   CM_EXIT },
} ;

// ---- numbers beside those of the bar ---------------------------------------------------------------------------------

static const struct { int Id ; int InBar ; } SameAs [] =
{
  // the toolbar's own, which the main window passes on to the editor
  { CM_FILENEW,           CM_NEWFILE },
  { CM_FILEOPEN,          CM_OPENFILE },
  { CM_FILESAVE,          CM_SAVE },
  { CM_FILECLOSE,         CM_CLOSECURRENTFILE },
  // one for each direction, of which the bar's entry sends the right one
  { CM_FILERENDER,        CM_STARTRENDER },
  { CM_RENDERSHOW,        CM_RENDERWINDOW },
  { CM_RENDERCLOSE,       CM_RENDERWINDOW },
  { CM_EOLCRLF,           CM_UNIXLINEENDS },
  { CM_EOLLF,             CM_UNIXLINEENDS },
  // the message pane's, where the bar's entry is for the text and the pane
  { CM_PANECOPY,          CM_COPY },
  { CM_PANESELECTALL,     CM_SELECTALL },
  { CM_PANEFIND,          CM_FIND },
  { CM_PANEFINDNEXT,      CM_FINDNEXT },
  { CM_PANEFINDPREVIOUS,  CM_FINDPREVIOUS },
  { CM_PANEFOLDALL,       CM_FOLDALL },
  { CM_PANEUNFOLDALL,     CM_UNFOLDALL },
  // the others
  { CM_CLOSEFILE,         CM_CLOSECURRENTFILE },
  { CM_FILEEXIT,          CM_EXIT },
  { CM_HELPLOOKUP,        CM_CONTEXTHELP },
  { CM_PREFERENCESDIALOG, CM_PREFERENCES },
  { CM_PROPERTIES,        CM_PREFSEDITING },
  { CM_KEYBINDINGS,       CM_PREFSKEYBOARD },
  { CM_MESSAGEOPTIONS,    CM_PREFSMESSAGES },
} ;

const std::vector<MenuRow>& BarRows ()
{
  return (BarTable) ;
}

const std::vector<MenuRow>& ClickRows ()
{
  return (ClickTable) ;
}

// ---- what stands behind a number -------------------------------------------------------------------------------------

static const MenuRow *BarRow (int Id)
{
  if (Id != 0)
    for (const MenuRow& row : BarTable)
      if (row.Id == Id)
        return (&row) ;
  return (NULL) ;
}

int CommandInBar (int Id)
{
  if (BarRow (Id) == NULL)
    for (const auto& same : SameAs)
      if (same.Id == Id)
        return (same.InBar) ;
  return (Id) ;
}

// the row that holds the texts of a number
static const MenuRow *TextRow (int Id)
{
  const MenuRow *row = BarRow (Id) ;

  if (row == NULL && Id != 0)
    for (const MenuRow& click : ClickTable)
      if (click.Id == Id && click.Text != NULL && click.Help != NULL)
        return (&click) ;
  return (row != NULL ? row : BarRow (CommandInBar (Id))) ;
}

static const char *TextOrNone (const char *Text)
{
  return (Text != NULL ? Text : "") ;
}

const char *CommandText (int Id)
{
  const MenuRow *row = TextRow (Id) ;
  return (row != NULL ? TextOrNone (row->Text) : "") ;
}

// the list that puts entries with this number into the menus; 0 if none does, or if they have sentences of their own
static int ListOfEntry (int Id)
{
  static const struct { int First ; int Last ; int List ; } lists [] =
  {
    { CM_FIRSTINSERTMENUITEM, CM_LASTINSERTMENUITEM, CM_LISTINSERT },
    { CM_FIRSTWINDOW,         CM_LASTWINDOW,         CM_LISTTABS },
    { CM_PLAYMACRO1,          CM_PLAYMACRO10,        CM_LISTMACROS },
    { CM_FIRSTSIZE,           CM_LASTSIZE,           CM_LISTSIZES },
  } ;

  for (const auto& list : lists)
    if (Id >= list.First && Id <= list.Last)
      return (list.List) ;
  return (0) ;
}

const char *CommandHelp (int Id)
{
  const MenuRow *row = TextRow (Id) ;

  if (row == NULL)
    row = BarRow (ListOfEntry (Id)) ;
  return (row != NULL ? TextOrNone (row->Help) : "") ;
}

const char *CommandWords (int Id)
{
  const MenuRow *row = TextRow (Id) ;
  return (row != NULL ? TextOrNone (row->Words) : "") ;
}

static std::string PlainText (const char *Text)
{
  static const std::string dots = " ..." ;
  std::string result ;

  for (const char *s = Text ; *s != '\0' ; s++)
  {
    if (*s == '&' && *++s == '\0')
      break ;
    result += *s ;
  }
  if (result.size () > dots.size () && result.compare (result.size () - dots.size (), dots.size (), dots) == 0)
    result.erase (result.size () - dots.size ()) ;
  return (result) ;
}

std::string CommandName (int Id)
{
  return (PlainText (CommandText (Id))) ;
}

std::string CommandPath (int Id)
{
  const MenuRow *row = BarRow (CommandInBar (Id)) ;
  std::string   path ;

  if (row == NULL)
    return ("") ;
  path = PlainText (row->Text) ;
  for (int level = row->Level ; level > 0 ; row--)
  {
    if (row->Level < level)
    {
      path = PlainText (row->Text) + " > " + path ;
      level = row->Level ;
    }
  }
  return (path) ;
}

int CommandHeading (int Id)
{
  const MenuRow *row = BarRow (CommandInBar (Id)) ;

  if (row == NULL)
    return (0) ;
  while (row->Level > 0)
    row-- ;
  return (row->Id) ;
}

const char *MenuHelpKeyword (int Id)
{
  // the help has pages for menus of these names: one that has none of its own shows what comes nearest
  static const struct { int Menu ; const char *Keyword ; } pages [] =
  {
    { CM_MENUFILE,     "File Menu" },
    { CM_MENUEDIT,     "Edit Menu" },
    { CM_MENUSEARCH,   "Search Menu" },
    { CM_MENUVIEW,     "Editor Menu" },
    { CM_MENUINSERT,   "Insert Menu" },
    { CM_MENURENDER,   "Render Menu" },
    { CM_MENUOPTIONS,  "Options Menu" },
    { CM_MENUTOOLS,    "Tools Menu" },
    { CM_MENUWINDOW,   "Window Menu" },
    { CM_CLICKTEXT,    "Edit Menu" },
    { CM_CLICKPANE,    "Edit Menu" },
    { CM_CLICKTAB,     "Window Menu" },
    { CM_CLICKRENDER,  "Render Window Menu" },
    { CM_CLICKPICTURE, "Render Window Menu" },
    { CM_CLICKTRAY,    "Render Menu" },
  } ;
  const int heading = CommandHeading (Id) ;

  for (const auto& page : pages)
    if (page.Menu == (heading != 0 ? heading : Id))
      return (page.Keyword) ;
  return ("welcome") ;
}

std::vector<int> CommandsInBar ()
{
  std::vector<int> result ;

  for (const MenuRow& row : BarTable)
    if (row.Kind == mrEntry || row.Kind == mrTick || row.Kind == mrBullet)
      result.push_back (row.Id) ;
  return (result) ;
}

// ---- making the menus ------------------------------------------------------------------------------------------------

static void AddEntry (HMENU Menu, int At, const MenuListEntry& Entry)
{
  MENUITEMINFO info = { sizeof (info) } ;
  std::string  text = Entry.Text ;

  info.fMask = MIIM_FTYPE | MIIM_STATE | MIIM_ID ;
  info.fType = Entry.Type ;
  info.fState = Entry.State ;
  info.wID = (UINT) Entry.Id ;
  if ((Entry.Type & MFT_SEPARATOR) == 0)
  {
    info.fMask |= MIIM_STRING ;
    info.dwTypeData = &text [0] ;
  }
  if (Entry.SubMenu != NULL)
  {
    info.fMask |= MIIM_SUBMENU ;
    info.hSubMenu = Entry.SubMenu ;
  }
  InsertMenuItem (Menu, (UINT) At, TRUE, &info) ;
}

static void AddEntry (HMENU Menu, const MenuListEntry& Entry)
{
  AddEntry (Menu, GetMenuItemCount (Menu), Entry) ;
}

std::string TextWithKey (const std::string& Text, const std::string& Key)
{
  return (Key.empty () ? Text : Text + "\t" + Key) ;
}

std::string CommandTip (int Id, const KeyTextFunction& KeyText)
{
  const std::string name = CommandName (CommandInBar (Id)) ;
  const std::string key = KeyText (CommandInBar (Id)) ;

  return (name.empty () || key.empty () ? name : name + " (" + key + ")") ;
}

// the gray line in the place of a list without entries
static MenuListEntry NoEntries (const MenuRow& List)
{
  return (MenuListEntry { List.Text, List.Id, NULL, 0, MFS_GRAYED }) ;
}

// the rows of the bar from Row on that belong to one menu, and to its sub-menus; Row is left behind them
static void FillMenu (HMENU Menu, size_t *Row)
{
  const int level = BarTable [*Row].Level ;

  while (*Row < BarTable.size () && BarTable [*Row].Level == level)
  {
    const MenuRow& row = BarTable [(*Row)++] ;
    HMENU          sub = NULL ;

    switch (row.Kind)
    {
      case mrMenu :
           sub = CreatePopupMenu () ;
           FillMenu (sub, Row) ;
           AddEntry (Menu, MenuListEntry { row.Text, row.Id, sub, 0, 0 }) ;
           break ;

      case mrLine :
           AddEntry (Menu, MenuListEntry { "", 0, NULL, MFT_SEPARATOR, 0 }) ;
           break ;

      case mrList :
           AddEntry (Menu, NoEntries (row)) ;
           break ;

      default :
           AddEntry (Menu, MenuListEntry { row.Text, row.Id, NULL, row.Kind == mrBullet ? (UINT) MFT_RADIOCHECK : 0, 0 }) ;
           break ;
    }
  }
}

HMENU MakeMenuBar ()
{
  HMENU  bar = CreateMenu () ;
  size_t row = 0 ;

  FillMenu (bar, &row) ;
  return (bar) ;
}

HMENU MakeClickMenu (int Menu, HMENU Bar, const KeyTextFunction& KeyText)
{
  size_t       at = 0 ;
  HMENU        menu ;
  MENUITEMINFO info = { sizeof (info) } ;
  MENUINFO     number = { sizeof (number), MIM_MENUDATA } ;

  while (at < ClickTable.size () && ClickTable [at].Id != Menu)
    at++ ;
  if (at == ClickTable.size () || ClickTable [at].Level != 0)
    return (NULL) ;
  menu = CreatePopupMenu () ;
  number.dwMenuData = (ULONG_PTR) Menu ;                // for MenuNumber
  SetMenuInfo (menu, &number) ;
  for (at++ ; at < ClickTable.size () && ClickTable [at].Level > 0 ; at++)
  {
    const MenuRow& row = ClickTable [at] ;
    MenuListEntry  entry = { row.Text != NULL ? row.Text : CommandText (row.Id), row.Id, NULL, 0, 0 } ;

    if (row.Kind == mrLine)
    {
      AddEntry (menu, MenuListEntry { "", 0, NULL, MFT_SEPARATOR, 0 }) ;
      continue ;
    }
    info.fMask = MIIM_STATE | MIIM_FTYPE ;
    if (GetMenuItemInfo (Bar, (UINT) row.Id, FALSE, &info))
    {
      entry.Type = info.fType & MFT_RADIOCHECK ;
      entry.State = info.fState & (MFS_GRAYED | MFS_CHECKED) ;
    }
    if (row.Kind == mrBarMenu)
      entry.SubMenu = FindMenu (Bar, row.Id) ;
    else
      entry.Text = TextWithKey (entry.Text, row.Key != NULL ? std::string (row.Key) : KeyText (row.Id)) ;
    AddEntry (menu, entry) ;
  }
  return (menu) ;
}

void DestroyClickMenu (HMENU Menu)
{
  // DestroyMenu destroys the sub-menus too, and these are the bar's
  for (int i = GetMenuItemCount (Menu) - 1 ; i >= 0 ; i--)
    if (GetSubMenu (Menu, i) != NULL)
      RemoveMenu (Menu, (UINT) i, MF_BYPOSITION) ;
  DestroyMenu (Menu) ;
}

void SetClickEntry (HMENU Menu, int Id, bool Enabled, const std::string& Text)
{
  MENUITEMINFO info = { sizeof (info) } ;
  std::string  text = Text ;

  EnableMenuItem (Menu, (UINT) Id, MF_BYCOMMAND | (Enabled ? MF_ENABLED : MF_GRAYED)) ;
  if (Text.empty ())
    return ;
  info.fMask = MIIM_STRING ;
  info.dwTypeData = &text [0] ;
  SetMenuItemInfo (Menu, (UINT) Id, FALSE, &info) ;
}

void RemoveClickEntries (HMENU Menu, const std::vector<int>& Ids)
{
  bool wanted = false ;                                 // a line may follow

  for (int id : Ids)
    RemoveMenu (Menu, (UINT) id, MF_BYCOMMAND) ;
  for (int i = 0 ; i < GetMenuItemCount (Menu) ; i++)
  {
    const bool line = (GetMenuState (Menu, (UINT) i, MF_BYPOSITION) & MF_SEPARATOR) != 0 && GetSubMenu (Menu, i) == NULL ;

    if (line && (!wanted || i == GetMenuItemCount (Menu) - 1))
      RemoveMenu (Menu, (UINT) i--, MF_BYPOSITION) ;
    else
      wanted = !line ;
  }
}

int TrackClickMenu (HMENU Menu, POINT Point, HWND Owner)
{
  // (a tablet for the right hand has its menus on the left of the pointer)
  const UINT side = GetSystemMetrics (SM_MENUDROPALIGNMENT) != 0 ? TPM_RIGHTALIGN : TPM_LEFTALIGN ;
  const int  id = (int) TrackPopupMenu (Menu, side | TPM_RIGHTBUTTON | TPM_RETURNCMD, Point.x, Point.y, 0, Owner, NULL) ;

  DestroyClickMenu (Menu) ;
  return (id) ;
}

HMENU FindMenu (HMENU Top, int Id)
{
  MENUITEMINFO info = { sizeof (info) } ;

  info.fMask = MIIM_SUBMENU ;
  return (Id != 0 && GetMenuItemInfo (Top, (UINT) Id, FALSE, &info) ? info.hSubMenu : NULL) ;
}

int MenuNumber (HMENU Top, HMENU Menu)
{
  MENUINFO number = { sizeof (number), MIM_MENUDATA } ;

  if (GetMenuInfo (Menu, &number) && number.dwMenuData != 0)
    return ((int) number.dwMenuData) ;
  for (int i = 0, id = 0 ; i < GetMenuItemCount (Top) ; i++)
  {
    MENUITEMINFO info = { sizeof (info) } ;

    info.fMask = MIIM_ID | MIIM_SUBMENU ;
    if (!GetMenuItemInfo (Top, (UINT) i, TRUE, &info) || info.hSubMenu == NULL)
      continue ;
    if (info.hSubMenu == Menu)
      return ((int) info.wID) ;
    if ((id = MenuNumber (info.hSubMenu, Menu)) != 0)
      return (id) ;
  }
  return (0) ;
}

int HighlightedNumber (WPARAM wParam, LPARAM lParam)
{
  MENUITEMINFO info = { sizeof (info) } ;

  // Windows gives the number of an entry, but the position of a sub-menu; 0xFFFF and no menu say that the menu has closed
  if (HIWORD (wParam) == 0xFFFF && lParam == 0)
    return (0) ;
  if ((HIWORD (wParam) & MF_POPUP) == 0)
    return (LOWORD (wParam)) ;
  info.fMask = MIIM_ID ;
  return (GetMenuItemInfo ((HMENU) lParam, LOWORD (wParam), TRUE, &info) ? (int) info.wID : 0) ;
}

void SetMenuKeys (HMENU Bar, const KeyTextFunction& KeyText)
{
  for (int id : CommandsInBar ())
  {
    std::string  text = TextWithKey (CommandText (id), KeyText (id)) ;
    MENUITEMINFO info = { sizeof (info) } ;

    info.fMask = MIIM_STRING ;
    info.dwTypeData = &text [0] ;
    SetMenuItemInfo (Bar, (UINT) id, FALSE, &info) ;
  }
}

// Where the entries of a list are now. A menu has one list at most, so they are what it has besides its other rows.
static bool FindList (HMENU Bar, int List, HMENU *Menu, int *At, int *Count)
{
  const MenuRow *list = BarRow (List) ;
  const MenuRow *row = list ;
  const MenuRow *end = BarTable.data () + BarTable.size () ;
  int           others = 0 ;

  if (list == NULL || list->Kind != mrList)
    return (false) ;
  while (row [-1].Level >= list->Level)
    row-- ;
  if ((*Menu = FindMenu (Bar, row [-1].Id)) == NULL)
    return (false) ;
  *At = 0 ;
  for ( ; row != end && row->Level >= list->Level ; row++)
  {
    if (row->Level == list->Level && row != list)
    {
      others++ ;
      if (row < list)
        (*At)++ ;
    }
  }
  *Count = GetMenuItemCount (*Menu) - others ;
  return (true) ;
}

void SetMenuList (HMENU Bar, int List, const std::vector<MenuListEntry>& Entries)
{
  HMENU menu ;
  int   at ;
  int   count ;

  if (!FindList (Bar, List, &menu, &at, &count))
    return ;
  while (count-- > 0)
    DeleteMenu (menu, (UINT) at, MF_BYPOSITION) ;
  if (Entries.empty ())
    AddEntry (menu, at, NoEntries (*BarRow (List))) ;
  for (MenuListEntry entry : Entries)
  {
    if (entry.SubMenu != NULL && entry.Id == 0)
      entry.Id = List ;
    AddEntry (menu, at++, entry) ;
  }
}

std::vector<MenuListEntry> TakeMenuEntries (HMENU Menu)
{
  std::vector<MenuListEntry> entries ;

  while (GetMenuItemCount (Menu) > 0)
  {
    MENUITEMINFO  info = { sizeof (info) } ;
    MenuListEntry entry = { "", 0, NULL, 0, 0 } ;

    info.fMask = MIIM_FTYPE | MIIM_STATE | MIIM_ID | MIIM_SUBMENU | MIIM_STRING ;
    GetMenuItemInfo (Menu, 0, TRUE, &info) ;                    // the length of the text
    if (info.cch > 0)
    {
      entry.Text.resize (info.cch + 1) ;
      info.dwTypeData = &entry.Text [0] ;
      info.cch++ ;
      GetMenuItemInfo (Menu, 0, TRUE, &info) ;
      entry.Text.resize (info.cch) ;
    }
    entry.Id = info.hSubMenu != NULL ? 0 : (int) info.wID ;
    entry.SubMenu = info.hSubMenu ;
    entry.Type = info.fType ;
    entry.State = info.fState ;
    entries.push_back (entry) ;
    RemoveMenu (Menu, 0, MF_BYPOSITION) ;                       // the sub-menu lives on
  }
  DestroyMenu (Menu) ;
  return (entries) ;
}

static void AddListCommands (HMENU Menu, int At, int Count, int List, const std::string& Place, std::vector<MenuListCommand> *Found)
{
  for (int i = At ; i < At + Count ; i++)
  {
    char          text [512] = "" ;
    HMENU         sub = GetSubMenu (Menu, i) ;

    GetMenuString (Menu, (UINT) i, text, sizeof (text), MF_BYPOSITION) ;
    if (char *key = strchr (text, '\t'))
      *key = '\0' ;
    MenuListCommand command = { (int) GetMenuItemID (Menu, i), PlainText (text), Place } ;
    if (sub != NULL)
      AddListCommands (sub, 0, GetMenuItemCount (sub), List, Place.empty () ? command.Text : Place + " > " + command.Text, Found) ;
    else if (command.Id != 0 && command.Id != List && !command.Text.empty ())
      Found->push_back (command) ;
  }
}

std::vector<MenuListCommand> MenuListCommands (HMENU Bar, int List)
{
  std::vector<MenuListCommand> found ;
  HMENU menu ;
  int   at ;
  int   count ;

  if (FindList (Bar, List, &menu, &at, &count))
    AddListCommands (menu, at, count, List, "", &found) ;
  return (found) ;
}

void EnableMenuList (HMENU Bar, int List, bool Enabled)
{
  HMENU menu ;
  int   at ;
  int   count ;

  if (!FindList (Bar, List, &menu, &at, &count))
    return ;
  for (int i = at ; i < at + count ; i++)
  {
    HMENU sub = GetSubMenu (menu, i) ;
    bool  nowhere = sub != NULL ? GetMenuItemCount (sub) == 0 : GetMenuItemID (menu, i) == (UINT) List ;
    EnableMenuItem (menu, (UINT) i, MF_BYPOSITION | (Enabled && !nowhere ? MF_ENABLED : MF_GRAYED)) ;
  }
}

}
