//******************************************************************************
///
/// @file tests/windows/tests_openfile.cpp
///
/// Unit tests for how the programs for Windows open the files that a render reads (vfeWinSession::OpenFile() in
/// vfe/win/vfeplatform.cpp): the editor can save a scene while it is being parsed.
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

#include <process.h>

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <string>

// configbase.h must always be the first POV file included within base *.cpp files
// (and as that's what we're testing, we should consider ourselves part of it);
// tests.h must follow suite.
#include "base/configbase.h"
#include "tests.h"

#include "base/stringutilities.h"
#include "vfe.h"

// this must be the last file included
#include "base/povdebug.h"

namespace
{

/// A few files below the temporary folder, removed at the end.
class Files
{
    public:
        Files()
        {
            const char *dir = std::getenv("TEMP");
            m_Name = std::string(dir != nullptr ? dir : ".") + "\\povtests-" + std::to_string((long long)_getpid()) + "-open-";
        }
        ~Files()
        {
            for (const char *name : { "scene.pov", "scene.pov.bak", "other.pov" })
                (void)std::remove(Name(name).c_str());
        }
        std::string Name(const std::string& file) const { return m_Name + file; }
        void Put(const std::string& file, const std::string& text) const
        {
            FILE *f = std::fopen(Name(file).c_str(), "wb");
            BOOST_REQUIRE(f != nullptr);
            BOOST_CHECK_EQUAL(std::fwrite(text.data(), 1, text.size(), f), text.size());
            std::fclose(f);
        }

    private:
        std::string m_Name;
};

/// Everything from here to the end of the file.
std::string Rest(FILE *f)
{
    std::string text;
    for (int c; (c = std::getc(f)) != EOF; )
        text += (char)c;
    return text;
}

FILE *Open(const vfe::vfeSession& session, const std::string& name, const char *mode)
{
    return session.OpenFile(pov_base::ASCIItoUCS2String(name.c_str()), mode);
}

} // end of anonymous namespace

BOOST_AUTO_TEST_SUITE( SceneFiles )

BOOST_AUTO_TEST_CASE( SavedWhileItIsRead )
{
    Files files;
    vfePlatform::vfeWinSession session;
    std::string text;

    for (int i = 0; i < 20000; i++)
        text += "sphere { " + std::to_string(i) + ", 1 }\r\n";
    files.Put("scene.pov", text);
    FILE *f = Open(session, files.Name("scene.pov"), "rb");
    BOOST_REQUIRE(f != nullptr);
    std::string read(1, (char)std::getc(f));

    // the first time it is saved the file is given another name, and a new one is written; after that it is written again
    BOOST_CHECK_EQUAL(std::rename(files.Name("scene.pov").c_str(), files.Name("scene.pov.bak").c_str()), 0);
    files.Put("scene.pov", "a new text");
    files.Put("scene.pov", "another one");

    // the render goes on with the text of its beginning
    BOOST_CHECK(read + Rest(f) == text);
    std::fclose(f);
    f = Open(session, files.Name("scene.pov"), "rb");
    BOOST_REQUIRE(f != nullptr);
    BOOST_CHECK_EQUAL(Rest(f), "another one");
    std::fclose(f);
}

BOOST_AUTO_TEST_CASE( RemovedWhileItIsRead )
{
    Files files;
    vfePlatform::vfeWinSession session;

    files.Put("scene.pov", "text");
    FILE *f = Open(session, files.Name("scene.pov"), "rb");
    BOOST_REQUIRE(f != nullptr);
    BOOST_CHECK_EQUAL(std::remove(files.Name("scene.pov").c_str()), 0);
    BOOST_CHECK_EQUAL(Rest(f), "text");
    std::fclose(f);
    BOOST_CHECK(Open(session, files.Name("scene.pov"), "rb") == nullptr);
}

BOOST_AUTO_TEST_CASE( ReadAsBefore )
{
    Files files;
    vfePlatform::vfeWinSession session;

    // the end of a line, and a Ctrl+Z, count only for text
    files.Put("scene.pov", "a\r\nb\x1a" "c");
    FILE *f = Open(session, files.Name("scene.pov"), "rb");
    BOOST_REQUIRE(f != nullptr);
    BOOST_CHECK_EQUAL(Rest(f), "a\r\nb\x1a" "c");
    BOOST_CHECK_EQUAL(std::fseek(f, 3, SEEK_SET), 0);
    BOOST_CHECK_EQUAL(std::getc(f), 'b');
    BOOST_CHECK_EQUAL(std::fseek(f, 0, SEEK_END), 0);
    BOOST_CHECK_EQUAL(std::ftell(f), 6);
    BOOST_CHECK_EQUAL(std::putc('x', f), EOF);
    std::fclose(f);
    f = Open(session, files.Name("scene.pov"), "r");
    BOOST_REQUIRE(f != nullptr);
    BOOST_CHECK_EQUAL(Rest(f), "a\nb");
    std::fclose(f);
}

BOOST_AUTO_TEST_CASE( NotThere )
{
    Files files;
    vfePlatform::vfeWinSession session;

    errno = 0;
    BOOST_CHECK(Open(session, files.Name("scene.pov"), "rb") == nullptr);
    BOOST_CHECK_EQUAL(errno, ENOENT);
    errno = 0;
    BOOST_CHECK(Open(session, files.Name("no such folder\\scene.pov"), "r") == nullptr);
    BOOST_CHECK_EQUAL(errno, ENOENT);
    // a folder is no file
    errno = 0;
    BOOST_CHECK(Open(session, std::getenv("TEMP"), "rb") == nullptr);
    BOOST_CHECK_EQUAL(errno, EACCES);
}

BOOST_AUTO_TEST_CASE( WrittenAsBefore )
{
    Files files;
    vfePlatform::vfeWinSession session;

    FILE *f = Open(session, files.Name("other.pov"), "wb");
    BOOST_REQUIRE(f != nullptr);
    std::fputs("one\n", f);
    std::fclose(f);
    f = Open(session, files.Name("other.pov"), "ab");
    BOOST_REQUIRE(f != nullptr);
    std::fputs("two\n", f);
    std::fclose(f);
    BOOST_CHECK(Open(session, files.Name("other.pov"), "wbx") == nullptr);
    f = Open(session, files.Name("other.pov"), "r+b");
    BOOST_REQUIRE(f != nullptr);
    BOOST_CHECK_EQUAL(Rest(f), "one\ntwo\n");
    std::fclose(f);
}

BOOST_AUTO_TEST_SUITE_END()
