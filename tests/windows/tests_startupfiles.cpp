//******************************************************************************
///
/// @file tests/windows/tests_startupfiles.cpp
///
/// POV-Ray unit tests for what POV-Ray for Windows does with files when it starts
/// (@ref windows/pvstartupfiles.h): the line ends of a text that is part of the
/// program, and how files are taken out of the editor's lists.
///
/// Which files go is said in `changes.txt`, v3.8.0-beta.3, "Changed Behaviour"
/// ("POV-Ray for Windows: when a new version is started ..."). The form of a list
/// entry is the one the editor writes (`PutSettings` in `windows/cmedit/settings.cpp`).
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

#include <cstdio>
#include <memory>
#include <string>
#include <vector>

// configbase.h must always be the first POV file included within base *.cpp files
// (and as that's what we're testing, we should consider ourselves part of it);
// tests.h must follow suite.
#include "base/configbase.h"
#include "tests.h"

#include "base/builtinfiles.h"
#include "../../windows/pvstartupfiles.h"

// this must be the last file included
#include "base/povdebug.h"

using namespace povwin;

namespace
{

std::string Convert(const std::string& text)
{
    return WithWindowsLineEnds(text.data(), text.size());
}

/// The list joined into one line, to compare it at a glance.
std::string Joined(const std::vector<std::string>& entries)
{
    std::string s;
    for (size_t i = 0; i < entries.size(); ++i)
        s += (i > 0 ? " | " : "") + entries[i];
    return s;
}

/// The files that 3.7 put into the list, as they are taken out.
std::vector<std::string> OldFiles()
{
    std::vector<std::string> files;
    files.push_back("C:\\Docs\\v3.7\\changes.txt");
    files.push_back("C:\\Docs\\v3.7\\revision.txt");
    return files;
}

BOOST_AUTO_TEST_SUITE( StartupFiles )

BOOST_AUTO_TEST_CASE( LineEndsBecomeThoseOfWindows )
{
    BOOST_CHECK_EQUAL(Convert("one\ntwo\n"), "one\r\ntwo\r\n");
    BOOST_CHECK_EQUAL(Convert("one\r\ntwo\r\n"), "one\r\ntwo\r\n");
    BOOST_CHECK_EQUAL(Convert("one\r\ntwo\nthree"), "one\r\ntwo\r\nthree");
    BOOST_CHECK_EQUAL(Convert("\n\n"), "\r\n\r\n");
    BOOST_CHECK_EQUAL(Convert(""), "");
    // the text is as long as it is said to be, whatever comes after it: a resource has no end mark
    BOOST_CHECK_EQUAL(WithWindowsLineEnds("one\ntwo\n", 4), "one\r\n");
}

BOOST_AUTO_TEST_CASE( BuiltinTextsAreKnownByTheirTypes )
{
    // all files that are built into the program: those with a zero byte in them are no texts, all others are
    int texts = 0;
    for (size_t i = 0; i < pov_base::kBuiltinFileCount; ++i)
    {
        const pov_base::BuiltinFileEntry& entry = pov_base::kBuiltinFiles[i];
        std::unique_ptr<pov_base::IMemStream> stream(pov_base::OpenBuiltinFile(entry));
        bool text = true;
        for (int c = stream->Read_Byte(); c != EOF; c = stream->Read_Byte())
            text = text && (c != 0);
        BOOST_CHECK_MESSAGE(IsTextFileName(entry.name) == text, entry.name << " is " << (text ? "a text" : "no text"));
        texts += text ? 1 : 0;
    }
    BOOST_CHECK(texts > 0 && texts < int(pov_base::kBuiltinFileCount));

    BOOST_CHECK(IsTextFileName("changes.txt"));
    BOOST_CHECK(IsTextFileName("<builtin>/COLORS.INC"));
    BOOST_CHECK(!IsTextFileName(".inc"));
    BOOST_CHECK(!IsTextFileName("inc"));
    BOOST_CHECK(!IsTextFileName("colors.inc.png"));
    BOOST_CHECK(!IsTextFileName(""));
}

BOOST_AUTO_TEST_CASE( OldFilesAreTakenOutOfTheList )
{
    std::vector<std::string> list;
    list.push_back("C:\\Docs\\v3.7\\Changes.txt,1,1,0,0,8,2");
    list.push_back("C:\\scenes\\a.pov,10,1,0,6,8,2");
    list.push_back("c:/docs/V3.7/REVISION.TXT,4000,1,3990,0,8,2");
    list.push_back("C:\\scenes\\b.pov,20,1,0,6,8,2");
    unsigned current = 4;

    BOOST_CHECK(RemoveFromFileList(list, OldFiles(), current));
    BOOST_CHECK_EQUAL(Joined(list), "C:\\scenes\\a.pov,10,1,0,6,8,2 | C:\\scenes\\b.pov,20,1,0,6,8,2");
    BOOST_CHECK_EQUAL(current, 2u);
}

BOOST_AUTO_TEST_CASE( OtherFilesStayInTheList )
{
    std::vector<std::string> list;
    list.push_back("C:\\Docs\\v3.8-beta\\changes.txt,1,1,0,0,8,2");
    list.push_back("");
    list.push_back("C:\\Docs\\v3.7\\changes.txt.bak,1,1,0,0,8,2");
    list.push_back("D:\\v3.7\\changes.txt,1,1,0,0,8,2");
    list.push_back("changes.txt");
    const std::string before = Joined(list);
    unsigned current = 3;

    BOOST_CHECK(!RemoveFromFileList(list, OldFiles(), current));
    BOOST_CHECK_EQUAL(Joined(list), before);
    BOOST_CHECK_EQUAL(current, 3u);
}

BOOST_AUTO_TEST_CASE( FileNamesWithCommas )
{
    std::vector<std::string> unwanted, list;
    unwanted.push_back("C:\\Docs, mine\\v3.7\\changes.txt");
    list.push_back("C:\\Docs\\x2c mine\\v3.7\\changes.txt,1,1,0,0,8,2");
    list.push_back("C:\\Docs\\x2c mine\\a.pov,1,1,0,0,8,2");
    unsigned current = 0;

    BOOST_CHECK(RemoveFromFileList(list, unwanted, current));
    BOOST_CHECK_EQUAL(Joined(list), "C:\\Docs\\x2c mine\\a.pov,1,1,0,0,8,2");
    BOOST_CHECK_EQUAL(current, 0u);
}

BOOST_AUTO_TEST_CASE( TabInFront )
{
    // the list: 3.7's changes.txt, a gap, a.pov, 3.7's revision.txt, b.pov, that is tabs 1 to 4 after the message window
    const char *entries[] = { "C:\\Docs\\v3.7\\changes.txt,1", "", "a.pov,1", "C:\\Docs\\v3.7\\revision.txt,1", "b.pov,1" };
    // tab in front before, and after: the message window; changes.txt, so the one after it; a.pov; revision.txt, so the one
    // after it; b.pov; a number beyond the end, which the editor treats as none
    const unsigned expected[][2] = { { 0, 0 }, { 1, 1 }, { 2, 1 }, { 3, 2 }, { 4, 2 }, { 9, 2 } };

    for (size_t i = 0; i < sizeof (expected) / sizeof (expected[0]); ++i)
    {
        std::vector<std::string> list(entries, entries + 5);
        unsigned current = expected[i][0];
        BOOST_CHECK(RemoveFromFileList(list, OldFiles(), current));
        BOOST_CHECK_EQUAL(Joined(list), "a.pov,1 | b.pov,1");
        BOOST_CHECK_MESSAGE(current == expected[i][1], "tab " << expected[i][0] << " became " << current << ", not " << expected[i][1]);
    }

    // the last file is taken out while it is in front: the one before it; and nothing at all is left: the message window
    std::vector<std::string> list(entries, entries + 4);
    unsigned current = 3;
    BOOST_CHECK(RemoveFromFileList(list, OldFiles(), current));
    BOOST_CHECK_EQUAL(current, 1u);
    list.assign(entries, entries + 2);
    current = 1;
    BOOST_CHECK(RemoveFromFileList(list, OldFiles(), current));
    BOOST_CHECK(list.empty());
    BOOST_CHECK_EQUAL(current, 0u);
}

BOOST_AUTO_TEST_CASE( PlacesOfOldListsOfChanges )
{
    std::vector<std::string> versions, folders;
    versions.push_back("v3.8");
    versions.push_back("v3.7");
    folders.push_back("D:\\Elsewhere\\");
    folders.push_back("");      // a version whose installer entered no folder

    // beside our own folder, in the folders of the installers, and in our own folder
    BOOST_CHECK_EQUAL(Joined(OldChangeLists("C:\\Docs\\v3.8-beta\\", versions, folders)),
                      "C:\\Docs\\v3.8\\changes.txt | C:\\Docs\\v3.8\\revision.txt | "
                      "C:\\Docs\\v3.7\\changes.txt | C:\\Docs\\v3.7\\revision.txt | "
                      "D:\\Elsewhere\\changes.txt | D:\\Elsewhere\\revision.txt | "
                      "C:\\Docs\\v3.8-beta\\changes.txt | C:\\Docs\\v3.8-beta\\revision.txt");
    BOOST_CHECK_EQUAL(Joined(OldChangeLists("C:/Docs/v3.8-beta/", std::vector<std::string>(1, "v3.7"), std::vector<std::string>())),
                      "C:/Docs/v3.7\\changes.txt | C:/Docs/v3.7\\revision.txt | "
                      "C:/Docs/v3.8-beta/changes.txt | C:/Docs/v3.8-beta/revision.txt");

    // what they are for
    std::vector<std::string> list;
    list.push_back("c:\\docs\\V3.7\\Changes.txt,1,1,0,0,8,2");
    list.push_back("C:\\Docs\\v3.7\\scenes\\changes.txt,1,1,0,0,8,2");
    list.push_back("D:\\Elsewhere\\revision.txt,1,1,0,0,8,2");
    unsigned current = 2;
    BOOST_CHECK(RemoveFromFileList(list, OldChangeLists("C:\\Docs\\v3.8-beta\\", versions, folders), current));
    BOOST_CHECK_EQUAL(Joined(list), "C:\\Docs\\v3.7\\scenes\\changes.txt,1,1,0,0,8,2");
    BOOST_CHECK_EQUAL(current, 1u);
}

BOOST_AUTO_TEST_SUITE_END()

}
// end of namespace
