//******************************************************************************
///
/// @file tests/windows/tests_permissions.cpp
///
/// Unit tests for the folders that a scene may read and write in the programs for Windows (vfeWinSession::TestAccessAllowed() in
/// vfe/win/vfeplatform.cpp).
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

#include <windows.h>
#include <direct.h>
#include <process.h>

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <string>
#include <thread>
#include <vector>

// configbase.h must always be the first POV file included within base *.cpp files
// (and as that's what we're testing, we should consider ourselves part of it);
// tests.h must follow suite.
#include "base/configbase.h"
#include "tests.h"

#include "base/stringutilities.h"
#include "vfe.h"

// this must be the last file included
#include "base/povdebug.h"

// What a session needs besides, and no test here uses: the start and the end of the messages between its threads (this program has a queue of
// its own for them, tests/source/povms_hooks.cpp), and what the user has set for shell-outs.

namespace vfe
{

bool POVMS_Init(void) { return true; }
void POVMS_Shutdown(void) { }

}

namespace pov_frontend
{

bool MinimizeShellouts(void) { return false; }
bool ShelloutsPermitted(void) { return false; }
bool NoShelloutWait(void) { return false; }

}

namespace
{

/// Folders of its own for a test: a scene's folder, which is the current one for as long as the test runs, and a few beside it.
class Folders
{
    public:
        Folders()
        {
            const char *dir = std::getenv("TEMP");
            char name[_MAX_PATH];
            // (the names are compared as text, so this one has to be the long one)
            BOOST_REQUIRE(GetLongPathNameA(dir != nullptr ? dir : ".", name, sizeof(name)) != 0);
            m_Name = std::string(name) + "\\povtests-" + std::to_string((long long)_getpid()) + "-access";
            BOOST_REQUIRE(_getcwd(m_Before, sizeof(m_Before)) != nullptr);
            for (const char *folder : { "", "\\scene", "\\scene\\in it", "\\pics", "\\pics\\in it", "\\pics 2", "\\other" })
            {
                m_Made.push_back(m_Name + folder);
                (void)_mkdir(m_Made.back().c_str());
            }
            BOOST_REQUIRE_EQUAL(_chdir((m_Name + "\\scene").c_str()), 0);
        }
        ~Folders()
        {
            (void)_chdir(m_Before);
            for (std::size_t i = m_Made.size(); i-- > 0;)
                (void)_rmdir(m_Made[i].c_str());
        }
        /// A folder as the program hands it over, with its separator at the end.
        std::string Folder(const std::string& name) const { return m_Name + "\\" + name + "\\"; }

    private:
        std::string                 m_Name;
        char                        m_Before[1024];
        std::vector<std::string>    m_Made;
};

/// A session as it is while a scene in one of these folders is rendered.
class Session : public vfePlatform::vfeWinSession
{
    public:
        explicit Session(const Folders& folders) { m_InputFilename = pov_base::ASCIItoUCS2String((folders.Folder("scene") + "scene.pov").c_str()); }
};

void Put(Session& session, const vfe::IOPathVector& read, const vfe::IOPathVector& write, const vfe::IOPathVector& closed)
{
    session.SetPaths(read, write, closed);
}

bool CanWrite(const Session& session, const std::string& name) { return session.TestAccessAllowed(pov_base::Path(name), true); }
bool CanRead(const Session& session, const std::string& name) { return session.TestAccessAllowed(pov_base::Path(name), false); }

} // end of anonymous namespace

BOOST_AUTO_TEST_SUITE( SceneAccess )

BOOST_AUTO_TEST_CASE( NoRestrictions )
{
    Folders folders;
    Session session(folders);

    BOOST_CHECK(CanWrite(session, folders.Folder("other") + "a.png"));
    BOOST_CHECK(CanRead(session, folders.Folder("other") + "a.png"));
}

BOOST_AUTO_TEST_CASE( WritingRestricted )
{
    Folders folders;
    Session session(folders);

    Put(session, {}, { vfe::IOPath(folders.Folder("pics"), false) }, {});
    BOOST_CHECK(CanWrite(session, folders.Folder("pics") + "a.png"));
    BOOST_CHECK(!CanWrite(session, folders.Folder("pics\\in it") + "a.png"));
    BOOST_CHECK(!CanWrite(session, folders.Folder("pics 2") + "a.png"));
    BOOST_CHECK(!CanWrite(session, folders.Folder("other") + "a.png"));
    BOOST_CHECK(!CanWrite(session, folders.Folder("pics") + "..\\other\\a.png"));
    // beside the scene, but not in the folders there
    BOOST_CHECK(CanWrite(session, "a.png"));
    BOOST_CHECK(CanWrite(session, folders.Folder("scene") + "a.png"));
    BOOST_CHECK(!CanWrite(session, "in it\\a.png"));
    // reading is free
    BOOST_CHECK(CanRead(session, folders.Folder("other") + "a.png"));

    // with the folders in it
    Put(session, {}, { vfe::IOPath(folders.Folder("pics"), true) }, {});
    BOOST_CHECK(CanWrite(session, folders.Folder("pics") + "a.png"));
    BOOST_CHECK(CanWrite(session, folders.Folder("pics\\in it") + "a.png"));
    BOOST_CHECK(!CanWrite(session, folders.Folder("pics 2") + "a.png"));

    // a closed folder stays closed, whatever is permitted, also beside the scene
    Put(session, {}, { vfe::IOPath(folders.Folder("pics"), true) }, { vfe::IOPath(folders.Folder("pics\\in it"), true), vfe::IOPath(folders.Folder("scene"), true) });
    BOOST_CHECK(CanWrite(session, folders.Folder("pics") + "a.png"));
    BOOST_CHECK(!CanWrite(session, folders.Folder("pics\\in it") + "a.png"));
    BOOST_CHECK(!CanWrite(session, "a.png"));
}

BOOST_AUTO_TEST_CASE( ReadingRestricted )
{
    Folders folders;
    Session session(folders);

    Put(session, { vfe::IOPath(folders.Folder("pics"), false) }, { vfe::IOPath(folders.Folder("other"), false) }, {});
    BOOST_CHECK(CanRead(session, folders.Folder("pics") + "a.png"));
    BOOST_CHECK(!CanRead(session, folders.Folder("pics\\in it") + "a.png"));
    BOOST_CHECK(!CanRead(session, folders.Folder("pics 2") + "a.png"));
    // where a scene may write it may also read, but not the other way round
    BOOST_CHECK(CanRead(session, folders.Folder("other") + "a.png"));
    BOOST_CHECK(!CanWrite(session, folders.Folder("pics") + "a.png"));
    // the scene's own folder, with those in it
    BOOST_CHECK(CanRead(session, "a.png"));
    BOOST_CHECK(CanRead(session, "in it\\a.png"));
}

/// The user can change the permissions while a render asks for files, from other threads: at no moment is anything allowed that neither the
/// old lists nor the new ones allow.
BOOST_AUTO_TEST_CASE( ChangedDuringARender )
{
    Folders folders;
    Session session(folders);
    const vfe::IOPathVector pics = { vfe::IOPath(folders.Folder("pics"), true) }, pics2 = { vfe::IOPath(folders.Folder("pics 2"), true) };
    const std::string file = folders.Folder("other") + "a.png";
    std::atomic<bool> stop(false);
    std::atomic<int> asked(0), allowed(0);
    std::vector<std::thread> render;

    Put(session, pics, pics, {});
    for (int i = 0; i < 3; i++)
        render.push_back(std::thread([&, i]
        {
            while (!stop)
            {
                allowed += session.TestAccessAllowed(pov_base::Path(file), i == 0);
                asked++;
            }
        }));
    const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(20);
    for (int i = 0; asked < 3000 && std::chrono::steady_clock::now() < end; i++)
    {
        Put(session, i % 2 == 0 ? pics2 : pics, i % 2 == 0 ? pics2 : pics, {});
        std::this_thread::yield();
    }
    stop = true;
    for (std::thread& thread : render)
        thread.join();
    BOOST_CHECK(asked >= 3000);
    BOOST_CHECK_EQUAL(int(allowed), 0);
}

BOOST_AUTO_TEST_SUITE_END()
