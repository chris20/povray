//******************************************************************************
///
/// @file tests/windows/tests_libfolders.cpp
///
/// Unit tests for the folders of Library_Path in an INI file and for changes to these lines (windows/pvlibfolders.cpp).
/// They are here and not with the tests of the interface because the file is understood by the real parser.
///
/// @copyright
/// @parblock
///
/// Persistence of Vision Ray Tracer ('POV-Ray') version 3.8.
/// Copyright 1991-2021 Persistence of Vision Raytracer Pty. Ltd.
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

#include <direct.h>
#include <process.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <algorithm>
#include <fstream>
#include <string>
#include <vector>

// configbase.h must always be the first POV file included within base *.cpp files
// (and as that's what we're testing, we should consider ourselves part of it);
// tests.h must follow suite.
#include "base/configbase.h"
#include "tests.h"

#include "../../windows/pvlibfolders.h"

// this must be the last file included
#include "base/povdebug.h"

using namespace povwin;

namespace
{

/// A folder of its own for a test, with the files that the test writes into it.
class TestFolder
{
    public:
        TestFolder()
        {
            const char *dir = std::getenv("TEMP");
            m_Name = std::string(dir != nullptr ? dir : ".") + "\\povtests-" + std::to_string((long long)_getpid()) + "-lib";
            (void)_mkdir(m_Name.c_str());
        }
        ~TestFolder()
        {
            for (const std::string& file : m_Files)
                std::remove(file.c_str());
            (void)_rmdir(m_Name.c_str());
        }
        const std::string& Name() const { return m_Name; }
        std::string Write(const char *name, const std::string& content)
        {
            m_Files.push_back(m_Name + "\\" + name);
            std::ofstream(m_Files.back().c_str(), std::ios::binary) << content;
            return m_Files.back();
        }

    private:
        std::string                 m_Name;
        std::vector<std::string>    m_Files;
};

/// Variables of the environment, for as long as the tests run; no variable has the name PVTEST_NONE.
struct Variables
{
    Variables() { _putenv("PVTEST_INC=C:\\inc"); _putenv("PVTEST_NAME=u"); }
};
const Variables kVariables;

std::string Joined(const std::vector<std::string>& texts)
{
    std::string s;
    for (const std::string& text : texts)
        s += (s.empty() ? "" : "|") + text;
    return s;
}

/// The folders that a file with this content names, with a bar between them.
std::string Folders(const std::string& content)
{
    TestFolder folder;
    return Joined(LibraryFolders(folder.Write("povray.ini", content)));
}

/// Each entry as "line:text>folders", with a sign behind it if it cannot be changed (`+`: the line has another setting, `"`: a
/// quotation mark is open, `@`: another file) and `!` if POV-Ray stops there.
std::string Entries(const LibraryList& list)
{
    std::string s;
    for (const LibraryEntry& entry : list.Entries())
    {
        s += (s.empty() ? "" : " ; ") + std::to_string((long long)entry.Line) + ":" + entry.Text + ">" + Joined(entry.Folders);
        s += entry.State == lsPlain ? "" : entry.State == lsMixed ? "+" : entry.State == lsOpenQuote ? "\"" : "@";
        s += entry.Error.empty() ? "" : "!";
    }
    return s;
}

std::string Entries(const std::string& content) { return Entries(LibraryList(content)); }

enum { kRemove, kUp, kDown };

/// The content after a change, or "no" if it was refused; then nothing may have changed.
std::string Changed(const std::string& content, int what, int entry)
{
    LibraryList list(content);
    const std::string before = Entries(list);
    const bool done = what == kRemove ? list.Remove(entry) : list.Move(entry, what == kUp ? -1 : 1);
    if (!done)
    {
        BOOST_CHECK_EQUAL(list.Content(), content);
        BOOST_CHECK_EQUAL(Entries(list), before);
        return "no";
    }
    // what the object says is what a new one says about the same bytes
    BOOST_CHECK_EQUAL(Entries(list), Entries(list.Content()));
    return list.Content();
}

std::string Added(const std::string& content, const std::string& folder)
{
    LibraryList list(content);
    if (!list.Add(folder))
    {
        BOOST_CHECK_EQUAL(list.Content(), content);
        return "no";
    }
    BOOST_CHECK_EQUAL(Entries(list), Entries(list.Content()));
    return list.Content();
}

/// Numbers in no order, the same in every run.
class Numbers
{
    public:
        Numbers() : m_State(20261231UL) {}
        int Below(int limit)
        {
            m_State = m_State * 1103515245UL + 12345UL;
            return int((m_State >> 16) & 0x7FFF) % limit;
        }

    private:
        unsigned long m_State;
};

} // end of anonymous namespace

BOOST_AUTO_TEST_SUITE( LibraryFolderTests )

    //--------------------------------------------------------------------------
    BOOST_AUTO_TEST_CASE( FoldersOfAFile )
    {
        BOOST_CHECK_EQUAL(LibraryFolders("C:\\there is no such folder\\povray.ini").size(), 0u);
        BOOST_CHECK_EQUAL(Folders(""), "");
        BOOST_CHECK_EQUAL(Folders("Width=800\r\n; Library_Path=\"C:\\no\"\r\n# Library_Path=C:\\no\r\n"), "");
        BOOST_CHECK_EQUAL(Folders("Library_Path=\"C:\\a b\"\r\nWidth=800\r\nLibrary_Path=C:\\c ; mine\r\n  library_path = 'D:\\x;y' # hers"),
                          "C:\\a b|C:\\c|D:\\x;y");
        // several in one line, and the short forms
        BOOST_CHECK_EQUAL(Folders("Library_Path=C:\\a, \"C:\\b b\" ,'C:\\c'\n+L\"C:\\s w\" +W800 +LC:\\t\nC:\\u\\\n"),
                          "C:\\a|C:\\b b|C:\\c|C:\\s w|C:\\t|C:\\u\\");
        // spaces without quotation marks
        BOOST_CHECK_EQUAL(Folders("Library_Path=C:\\Program Files\\inc\nLibrary_Path=C:\\z"), "C:\\Program Files\\inc|C:\\z");
        // what belongs to a section does not count
        BOOST_CHECK_EQUAL(Folders("Library_Path=C:\\a\n[big]\nLibrary_Path=C:\\b\n"), "C:\\a");
    }

    //--------------------------------------------------------------------------
    // What a name stands for is POV-Ray's own rule.
    BOOST_AUTO_TEST_CASE( NamesAreReplaced )
    {
        const char *home = std::getenv("USERPROFILE");
        if (home != nullptr)
            BOOST_CHECK_EQUAL(Folders("Library_Path=~/pov inc\n"), std::string(home) + "/pov inc");
        BOOST_CHECK_EQUAL(Folders("Library_Path=\"$PVTEST_INC\\a\"\nLibrary_Path=${PVTEST_INC}x\nLibrary_Path=C:\\%PVTEST_NAME%\\b\n"),
                          "C:\\inc\\a|C:\\incx|C:\\u\\b");
        BOOST_CHECK_EQUAL(Folders("Library_Path=\"C:\\$$PVTEST_INC\"\nLibrary_Path=C:\\%%PVTEST_NAME%\nLibrary_Path=C:\\%PVTEST_NONE%\n"),
                          "C:\\$PVTEST_INC|C:\\%PVTEST_NAME%|C:\\%PVTEST_NONE%");
        // a letter that is not in ASCII arrives as the byte that the file system is asked with, whichever way it is written
        BOOST_CHECK_EQUAL(Folders("Library_Path=\"C:\\caf\xE9\"\nLibrary_Path=\"C:\\caf\xC3\xA9\"\n"), "C:\\caf\xE9|C:\\caf\xE9");
        // POV-Ray does not get beyond a variable that is not there
        BOOST_CHECK_EQUAL(Folders("Library_Path=C:\\a\nLibrary_Path=$PVTEST_NONE\\b\nLibrary_Path=C:\\c\n"), "C:\\a");
    }

    //--------------------------------------------------------------------------
    BOOST_AUTO_TEST_CASE( FilesThatAreIncluded )
    {
        TestFolder folder;
        folder.Write("inner.ini", "Library_Path=C:\\inner\n");
        folder.Write("other.ini", "Library_Path=C:\\x\nInclude_Ini=\"" + folder.Name() + "\\inner.ini\"\nLibrary_Path=C:\\y\n");
        const std::string file = folder.Write("povray.ini",
            "Library_Path=C:\\a\nInclude_Ini=\"" + folder.Name() + "\\other.ini\"\nLibrary_Path=C:\\b\n");
        BOOST_CHECK_EQUAL(Joined(LibraryFolders(file)), "C:\\a|C:\\x|C:\\inner|C:\\y|C:\\b");

        // a file that is looked for beside the scene is not known here: the list goes on
        BOOST_CHECK_EQUAL(Folders("Library_Path=C:\\a\nInclude_Ini=pvtest-not-there.ini\nLibrary_Path=C:\\b\n"), "C:\\a|C:\\b");
        // one that includes itself comes to an end
        const std::string round = folder.Name() + "\\round.ini";
        folder.Write("round.ini", "Library_Path=C:\\r\nInclude_Ini=\"" + round + "\"\n");
        BOOST_CHECK(LibraryFolders(round).size() < 1000u);
    }

    //--------------------------------------------------------------------------
    BOOST_AUTO_TEST_CASE( EntriesOfAFile )
    {
        BOOST_CHECK_EQUAL(Entries(""), "");
        BOOST_CHECK_EQUAL(Entries("; no\r\nLibrary_Path=\"C:\\a b\" ; mine\r\n\r\nlibrary_path = C:\\c   # hers"),
                          "2:C:\\a b>C:\\a b ; 4:C:\\c>C:\\c");
        // as it is written, and what becomes of it
        BOOST_CHECK_EQUAL(Entries("Library_Path='$PVTEST_INC\\a'\n"), "1:$PVTEST_INC\\a>C:\\inc\\a");
        // several in one line are one entry
        BOOST_CHECK_EQUAL(Entries("Library_Path = C:\\a, \"C:\\b b\" ; two\n"), "1:C:\\a, \"C:\\b b\">C:\\a|C:\\b b");
        BOOST_CHECK_EQUAL(Entries("  +L\"C:\\s w\" +LC:\\t;x\n"), "1:+L\"C:\\s w\" +LC:\\t>C:\\s w|C:\\t");
        BOOST_CHECK_EQUAL(Entries("C:\\u\\\n"), "1:C:\\u\\>C:\\u\\");
        // the line sets something else as well
        BOOST_CHECK_EQUAL(Entries("Width=5\n+W800 +LC:\\t\nLibrary_Path=C:\\a\n"), "2:+W800 +LC:\\t>C:\\t+ ; 3:C:\\a>C:\\a");
        // the empty name is one that POV-Ray takes
        BOOST_CHECK_EQUAL(Entries("Library_Path=\"\"\nLibrary_Path=C:\\a\n"), "1:> ; 2:C:\\a>C:\\a");
        // every way to end a line, counted as POV-Ray counts
        BOOST_CHECK_EQUAL(Entries("\nWidth=5\r\n\rLibrary_Path=C:\\a\r\r\nLibrary_Path=C:\\b\n\rLibrary_Path=C:\\c"),
                          "4:C:\\a>C:\\a ; 6:C:\\b>C:\\b ; 7:C:\\c>C:\\c");
        // sections are for other files
        BOOST_CHECK_EQUAL(Entries("Library_Path=C:\\a\n[Library_Path]\nLibrary_Path=C:\\b\n"), "1:C:\\a>C:\\a");
    }

    //--------------------------------------------------------------------------
    // The lines are shown although POV-Ray does not get beyond one of them, or beyond another line of the file.
    BOOST_AUTO_TEST_CASE( EntriesWithErrors )
    {
        const LibraryList list("Library_Path=C:\\a\nLibrary_Path=\"$PVTEST_NONE\\b\"\nLibrary_Path=C:\\c\n[x]\nLibrary_Path=C:\\d\n");
        BOOST_CHECK_EQUAL(Entries(list), "1:C:\\a>C:\\a ; 2:$PVTEST_NONE\\b>! ; 3:C:\\c>C:\\c");
        BOOST_REQUIRE_EQUAL(list.Entries().size(), 3u);
        BOOST_CHECK_EQUAL(list.ErrorLine(), 2);
        BOOST_CHECK_EQUAL(list.Error(), list.Entries()[1].Error);
        BOOST_CHECK(list.Error().find("$PVTEST_NONE") != std::string::npos);
        BOOST_CHECK(list.Error().find('\n') == std::string::npos);
        // the first of two in a line is read
        BOOST_CHECK_EQUAL(Entries("Library_Path=C:\\a, $PVTEST_NONE, C:\\b\nLibrary_Path=C:\\c\n"),
                          "1:C:\\a, $PVTEST_NONE, C:\\b>C:\\a! ; 2:C:\\c>C:\\c");
        // two such lines
        BOOST_CHECK_EQUAL(Entries("Library_Path=$PVTEST_NONE\nLibrary_Path=$PVTEST_NONE\\x\n"), "1:$PVTEST_NONE>! ; 2:$PVTEST_NONE\\x>!");

        const LibraryList other("Library_Path=C:\\a\nWdith=5\nLibrary_Path=C:\\c\n");
        BOOST_CHECK_EQUAL(Entries(other), "1:C:\\a>C:\\a ; 3:C:\\c>C:\\c");
        BOOST_CHECK_EQUAL(other.ErrorLine(), 2);
        BOOST_CHECK(other.Error().find("Wdith") != std::string::npos);

        // a warning is no error
        const LibraryList spaces("Library_Path=C:\\Program Files\\inc\n");
        BOOST_CHECK_EQUAL(Entries(spaces), "1:C:\\Program Files\\inc>C:\\Program Files\\inc");
        BOOST_CHECK_EQUAL(spaces.ErrorLine(), 0);
        BOOST_CHECK_EQUAL(spaces.Error(), "");

        // a quotation mark without its second one takes in what follows
        BOOST_CHECK_EQUAL(Entries("Width=5\nLibrary_Path=\"C:\\a\nHeight=6\n"), "2:C:\\a ...>C:\\a\nHeight=6\n\"");
        BOOST_CHECK_EQUAL(Entries("Library_Path=\"C:\\a\nLibrary_Path=\"C:\\b\"\n").substr(0, 11), "1:C:\\a ...>");
    }

    //--------------------------------------------------------------------------
    BOOST_AUTO_TEST_CASE( EntriesOfOtherFiles )
    {
        TestFolder folder;
        const std::string other = folder.Write("other.ini", "Library_Path=C:\\x\nLibrary_Path=C:\\y\n");
        const LibraryList list("Library_Path=C:\\a\nInclude_Ini=\"" + other + "\"\nLibrary_Path=C:\\b\n");
        BOOST_CHECK_EQUAL(Entries(list), "1:C:\\a>C:\\a ; 2:C:\\x>C:\\x@ ; 2:C:\\y>C:\\y@ ; 3:C:\\b>C:\\b");
        BOOST_REQUIRE_EQUAL(list.Entries().size(), 4u);
        BOOST_CHECK_EQUAL(list.Entries()[1].Other, other);
        BOOST_CHECK_EQUAL(list.Entries()[0].Other, "");
        // an error in it is one of this file, in the line that names it
        const std::string bad = folder.Write("bad.ini", "Library_Path=C:\\x\nWdith=3\n");
        const LibraryList stopped("Library_Path=C:\\a\nInclude_Ini=\"" + bad + "\"\nLibrary_Path=C:\\b\n");
        BOOST_CHECK_EQUAL(Entries(stopped), "1:C:\\a>C:\\a ; 2:C:\\x>C:\\x@ ; 3:C:\\b>C:\\b");
        BOOST_CHECK_EQUAL(stopped.ErrorLine(), 2);
    }

    //--------------------------------------------------------------------------
    BOOST_AUTO_TEST_CASE( RemoveALine )
    {
        BOOST_CHECK_EQUAL(Changed("; top\r\nLibrary_Path=C:\\a ; x\r\n\r\nWidth=5\r\n", kRemove, 0), "; top\r\n\r\nWidth=5\r\n");
        BOOST_CHECK_EQUAL(Changed("Library_Path=C:\\a\nLibrary_Path=C:\\b\nLibrary_Path=C:\\c", kRemove, 1), "Library_Path=C:\\a\nLibrary_Path=C:\\c");
        BOOST_CHECK_EQUAL(Changed("Library_Path=C:\\a\nLibrary_Path=C:\\b", kRemove, 1), "Library_Path=C:\\a\n");
        BOOST_CHECK_EQUAL(Changed("Library_Path=C:\\a", kRemove, 0), "");
        BOOST_CHECK_EQUAL(Changed("Library_Path=C:\\a, C:\\b\rWidth=5", kRemove, 0), "Width=5");
        // the line at which every render stops can go, and what it kept from being read counts again
        BOOST_CHECK_EQUAL(Changed("Library_Path=C:\\a\nLibrary_Path=$PVTEST_NONE\nWidth=5\nLibrary_Path=C:\\c\n", kRemove, 1),
                          "Library_Path=C:\\a\nWidth=5\nLibrary_Path=C:\\c\n");
        BOOST_CHECK_EQUAL(Changed("Library_Path=C:\\a\nWdith=4\nLibrary_Path=C:\\c\n", kRemove, 1), "Library_Path=C:\\a\nWdith=4\n");
        // not what else is in the line, nor what is in another file, nor what an open quotation mark has taken in
        BOOST_CHECK_EQUAL(Changed("+W800 +LC:\\t\n", kRemove, 0), "no");
        BOOST_CHECK_EQUAL(Changed("Library_Path=\"C:\\a\nWidth=5\n", kRemove, 0), "no");
        TestFolder folder;
        BOOST_CHECK_EQUAL(Changed("Include_Ini=\"" + folder.Write("other.ini", "Library_Path=C:\\x\n") + "\"\n", kRemove, 0), "no");
        BOOST_CHECK_EQUAL(Changed("Library_Path=C:\\a\n", kRemove, 1), "no");
        BOOST_CHECK_EQUAL(Changed("Library_Path=C:\\a\n", kRemove, -1), "no");
    }

    //--------------------------------------------------------------------------
    // Two lines change places with what is written behind them; the ends of the lines stay where they are.
    BOOST_AUTO_TEST_CASE( MoveALine )
    {
        const std::string content = "; top\r\nLibrary_Path=\"C:\\a a\" ; first\r\nWidth=5\n  library_path=C:\\b;second\nLibrary_Path=$PVTEST_INC";
        BOOST_CHECK_EQUAL(Changed(content, kDown, 0),
                          "; top\r\n  library_path=C:\\b;second\r\nWidth=5\nLibrary_Path=\"C:\\a a\" ; first\nLibrary_Path=$PVTEST_INC");
        BOOST_CHECK_EQUAL(Changed(content, kUp, 2),
                          "; top\r\nLibrary_Path=\"C:\\a a\" ; first\r\nWidth=5\nLibrary_Path=$PVTEST_INC\n  library_path=C:\\b;second");
        BOOST_CHECK_EQUAL(Changed(content, kUp, 1), Changed(content, kDown, 0));
        BOOST_CHECK_EQUAL(Changed(content, kUp, 0), "no");
        BOOST_CHECK_EQUAL(Changed(content, kDown, 2), "no");
        BOOST_CHECK_EQUAL(Changed(content, kDown, 3), "no");
        // a line with several folders moves as one
        BOOST_CHECK_EQUAL(Changed("Library_Path=C:\\a, C:\\b\n+LC:\\c\n", kDown, 0), "+LC:\\c\nLibrary_Path=C:\\a, C:\\b\n");

        // past a line that has to stay
        BOOST_CHECK_EQUAL(Changed("Library_Path=C:\\a\nHeight=6\n+W800 +LC:\\t\nWidth=5", kDown, 0),
                          "Height=6\n+W800 +LC:\\t\nLibrary_Path=C:\\a\nWidth=5");
        BOOST_CHECK_EQUAL(Changed("Width=5\n+W800 +LC:\\t\nHeight=6\r\nLibrary_Path=C:\\a", kUp, 1),
                          "Width=5\nLibrary_Path=C:\\a\n+W800 +LC:\\t\r\nHeight=6");
        BOOST_CHECK_EQUAL(Changed("+W800 +LC:\\t\nLibrary_Path=C:\\a\n", kDown, 0), "no");
        // and past all that comes from another file
        TestFolder folder;
        const std::string include = "Include_Ini=\"" + folder.Write("other.ini", "Library_Path=C:\\x\nLibrary_Path=C:\\y\n") + "\"\n";
        BOOST_CHECK_EQUAL(Changed("Library_Path=C:\\a\n" + include + "Width=5\n", kDown, 0), include + "Library_Path=C:\\a\nWidth=5\n");
        BOOST_CHECK_EQUAL(Changed(include + "Width=5\nLibrary_Path=C:\\a\n", kUp, 2), "Library_Path=C:\\a\n" + include + "Width=5\n");

        // where the moved line is then
        LibraryList list("Library_Path=C:\\a\n" + include + "Library_Path=C:\\b\n");
        BOOST_CHECK_EQUAL(list.PlaceAfter(0, 1), 2);
        BOOST_REQUIRE(list.Move(0, 1));
        BOOST_CHECK_EQUAL(list.Entries()[2].Text, "C:\\a");
        BOOST_CHECK_EQUAL(list.PlaceAfter(2, -1), 0);
        BOOST_CHECK_EQUAL(list.PlaceAfter(2, 1), 3);
        BOOST_CHECK_EQUAL(list.PlaceAfter(3, 1), -1);
        BOOST_CHECK_EQUAL(list.PlaceAfter(0, 1), -1);
        BOOST_CHECK_EQUAL(list.PlaceAfter(0, -1), -1);
        BOOST_CHECK_EQUAL(list.PlaceAfter(9, -1), -1);
    }

    //--------------------------------------------------------------------------
    BOOST_AUTO_TEST_CASE( AddAFolder )
    {
        // behind the last one, with the file's own ends of lines
        BOOST_CHECK_EQUAL(Added("; top\nLibrary_Path=C:\\a ; x\nWidth=5\n", "C:\\b b\\"), "; top\nLibrary_Path=C:\\a ; x\nLibrary_Path=\"C:\\b b\"\nWidth=5\n");
        BOOST_CHECK_EQUAL(Added("Library_Path=C:\\a\r\nLibrary_Path=C:\\b", "D:\\"), "Library_Path=C:\\a\r\nLibrary_Path=C:\\b\r\nLibrary_Path=\"D:\\\"\r\n");
        BOOST_CHECK_EQUAL(Added("Width=5\n+W800 +LC:\\t\nHeight=6\n", "C:\\b"), "Width=5\n+W800 +LC:\\t\nLibrary_Path=\"C:\\b\"\nHeight=6\n");
        // the first one: at the end of what every render reads
        BOOST_CHECK_EQUAL(Added("", "C:\\b\\"), "Library_Path=\"C:\\b\"\r\n");
        BOOST_CHECK_EQUAL(Added("; top\nWidth=5\n", "C:\\b\\"), "; top\nWidth=5\nLibrary_Path=\"C:\\b\"\n");
        BOOST_CHECK_EQUAL(Added("; top\r\nWidth=5", "C:\\b\\"), "; top\r\nWidth=5\r\nLibrary_Path=\"C:\\b\"\r\n");
        BOOST_CHECK_EQUAL(Added("Width=5\n[big]\nWidth=9\n", "C:\\b"), "Width=5\nLibrary_Path=\"C:\\b\"\n[big]\nWidth=9\n");
        BOOST_CHECK_EQUAL(Added("Width=5\n\n; the big ones\n; for print\n[big]\nWidth=9\n", "C:\\b"),
                          "Width=5\n\nLibrary_Path=\"C:\\b\"\n; the big ones\n; for print\n[big]\nWidth=9\n");
        BOOST_CHECK_EQUAL(Added("; all of them\n[big]\nWidth=9\n", "C:\\b"), "; all of them\nLibrary_Path=\"C:\\b\"\n[big]\nWidth=9\n");
        // behind what another file has
        TestFolder folder;
        const std::string include = "Include_Ini=\"" + folder.Write("other.ini", "Library_Path=C:\\x\n") + "\"\n";
        BOOST_CHECK_EQUAL(Added("Library_Path=C:\\a\n" + include + "Width=5\n", "C:\\b"),
                          "Library_Path=C:\\a\n" + include + "Library_Path=\"C:\\b\"\nWidth=5\n");

        // a name that looks like something else comes back as itself
        static const char *const kNames[] = {
            "C:\\$PVTEST_INC", "C:\\${PVTEST_INC}\\x", "C:\\%PVTEST_NAME%", "C:\\%PVTEST_NONE%\\y", "C:\\a$b c", "C:\\100% of $5", "C:\\$$PVTEST_INC",
            "C:\\it's", "C:\\semi;colon", "C:\\number # 1", "C:\\a,b", "C:\\[x]", "C:\\a=b", "C:\\caf\xE9", "C:\\\xC3\xA9", "C:\\\xE2\x82\xAC 5",
            "\\\\server\\share\\inc", "C:\\ends with a dot." };
        for (const char *name : kNames)
        {
            LibraryList list("Library_Path=C:\\a\r\n");
            BOOST_CHECK_MESSAGE(list.Add(name), name);
            BOOST_REQUIRE_EQUAL(list.Entries().size(), 2u);
            BOOST_CHECK_EQUAL(Joined(list.Entries()[1].Folders), name);
            BOOST_CHECK(list.Entries()[1].State == lsPlain);
            BOOST_CHECK_EQUAL(Folders(list.Content()), std::string("C:\\a|") + name);
        }

        // in a file that POV-Ray cannot read to its end
        BOOST_CHECK_EQUAL(Added("Library_Path=C:\\a\nLibrary_Path=$PVTEST_NONE\n", "C:\\b"),
                          "Library_Path=C:\\a\nLibrary_Path=$PVTEST_NONE\nLibrary_Path=\"C:\\b\"\n");
        BOOST_CHECK_EQUAL(Added("Wdith=5\n", "C:\\b"), "Wdith=5\nLibrary_Path=\"C:\\b\"\n");
        // what is added behind an open quotation mark would only become a part of the name
        BOOST_CHECK_EQUAL(Added("Library_Path=\"C:\\a\nWidth=5\n", "C:\\b"), "no");
        BOOST_CHECK_EQUAL(Added("Width=5\n", ""), "no");

        // it is there already, in whichever way it is written
        const LibraryList list("Library_Path=C:\\Inc\\\nLibrary_Path=$PVTEST_INC\\x, D:/y\n");
        BOOST_CHECK_EQUAL(list.Find("c:\\inc"), 0);
        BOOST_CHECK_EQUAL(list.Find("C:\\inc\\X\\"), 1);
        BOOST_CHECK_EQUAL(list.Find("d:\\y\\"), 1);
        BOOST_CHECK_EQUAL(list.Find("C:\\inc\\z"), -1);
    }

    //--------------------------------------------------------------------------
    // Files of every kind of line, changed again and again: the folders come in the order that was asked for, and every other line
    // is as it was.
    BOOST_AUTO_TEST_CASE( ManyChanges )
    {
        static const char *const kLibrary[] = {
            "Library_Path=\"C:\\a %d\"", "library_path = C:\\b%d ; mine", "  Library_Path=C:\\c d%d", "Library_Path='C:\\e%d', C:\\f,\"C:\\g h\"#x",
            "+LC:\\i%d", "+L\"C:\\j k%d\" +LC:\\l", "C:\\m%d\\", "Library_Path=$PVTEST_INC\\n%d", "Library_Path=\"~/o%d\"", "Library_Path=\"C:\\p%d\\\"",
            "Library_Path=\"C:\\caf\xE9%d\"", "Library_Path=\"C:\\\xC3\xA9%d\"", "Library_Path=\"\\\\q\\r%d\"" };
        static const char *const kOthers[] = {
            "", "; Library_Path=C:\\no%d", "Width=%d", "  Height = %d ; and a remark", "# %d", "+A0.%d -D", "+W%d +LC:\\t%d", "Output_File_Name=\"a b%d.png\"",
            "Pre_Scene_Command=\"C:\\x y.exe\" -a %d", "\t", ";", "Declare=v=%d" };
        static const char *const kStops[] = { "Library_Path=$PVTEST_NONE%d", "Wdith=%d", "Width=x%d" };
        static const char *const kEnds[] = { "\r\n", "\n", "\r" };
        Numbers random;
        int changed = 0, refused = 0;

        for (int n = 0; n < 1500; ++n)
        {
            std::string content;
            const int count = random.Below(12);
            const char *end = kEnds[random.Below(3)];
            for (int i = 0; i < count; ++i)
            {
                char line[200];
                const int kind = random.Below(20);
                const char *form = (kind == 0) ? kStops[random.Below(3)]
                                 : (kind < 11) ? kLibrary[random.Below(sizeof(kLibrary) / sizeof(kLibrary[0]))]
                                               : kOthers[random.Below(sizeof(kOthers) / sizeof(kOthers[0]))];
                sprintf(line, form, n * 100 + i, i);
                content += line;
                if (i + 1 < count || random.Below(4) != 0)
                    content += end;
            }
            if (random.Below(4) == 0)
            {
                if (!content.empty() && (content[content.size() - 1] != end[std::strlen(end) - 1]))
                    content += end;
                content += std::string("[part]") + end + "Library_Path=C:\\never" + end;
            }

            LibraryList list(content);
            for (int step = 0; step < 6; ++step)
            {
                const std::vector<LibraryEntry> before = list.Entries();
                const std::string bytes = list.Content();
                std::vector<LibraryEntry> after = before;
                const int what = random.Below(4);
                const int entry = before.empty() ? 0 : random.Below(int(before.size()));
                const bool plain = !before.empty() && (before[entry].State == lsPlain);
                bool may = plain, done;
                if (what == 3)
                {
                    const std::string name = "C:\\new " + std::to_string((long long)(n * 100 + step));
                    LibraryEntry added = LibraryEntry();
                    added.Text = name;
                    added.Folders.push_back(name);
                    after.push_back(added);
                    may = true;
                    done = list.Add(name + "\\");
                }
                else if (what == 2)
                {
                    if (may)
                        after.erase(after.begin() + entry);
                    done = list.Remove(entry);
                }
                else
                {
                    const int other = (what == 0) ? entry - 1 : entry + 1;
                    may = plain && (other >= 0) && (size_t(other) < before.size());
                    if (may)
                        std::swap(after[entry], after[other]);
                    done = list.Move(entry, (what == 0) ? -1 : 1);
                }
                BOOST_CHECK_MESSAGE(done == may, "[" << bytes << "] " << what << " " << entry << ": " << done << " for " << may);
                if (!done)
                {
                    BOOST_CHECK_EQUAL(list.Content(), bytes);
                    ++refused;
                    continue;
                }
                ++changed;
                // the folders
                const std::vector<LibraryEntry>& now = list.Entries();
                bool same = now.size() == after.size();
                for (size_t i = 0; same && (i < now.size()); ++i)
                    same = (now[i].Text == after[i].Text) && (now[i].Folders == after[i].Folders) && (now[i].State == after[i].State);
                BOOST_CHECK_MESSAGE(same, "[" << bytes << "] " << what << " " << entry << " -> [" << list.Content() << "]");
                BOOST_CHECK_EQUAL(Entries(list), Entries(list.Content()));
                // and the bytes of all other lines, in their order
                std::vector<std::string> rest[2];
                for (int pass = 0; pass < 2; ++pass)
                {
                    const std::string& text = (pass == 0) ? bytes : list.Content();
                    std::string line;
                    for (size_t i = 0; i <= text.size(); ++i)
                    {
                        if ((i < text.size()) && (text[i] != '\r') && (text[i] != '\n'))
                        {
                            line += text[i];
                            continue;
                        }
                        const LibraryList alone(line);
                        if (!line.empty() && (alone.Entries().empty() || (alone.Entries()[0].State != lsPlain)))
                            rest[pass].push_back(line);
                        line.clear();
                    }
                }
                BOOST_CHECK_MESSAGE(rest[0] == rest[1], "[" << bytes << "] " << what << " " << entry << " -> [" << list.Content() << "]");
            }
        }
        BOOST_CHECK_MESSAGE(changed > 3000, changed << " changes");
        BOOST_CHECK_MESSAGE(refused > 500, refused << " refused");
    }

BOOST_AUTO_TEST_SUITE_END()
