//******************************************************************************
///
/// @file tests/windows/tests_continuefile.cpp
///
/// Unit tests for what POV-Ray for Windows says about an unfinished picture before a render goes on with it (windows/pvcontinuefile.cpp):
/// which pictures count as finished. The engine decides that itself when the render starts (StartRender() in
/// source/frontend/renderfrontend.h), and leaves out those that are; what the program says must be the same.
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
#include <fstream>
#include <string>
#include <vector>

// configbase.h must always be the first POV file included within base *.cpp files
// (and as that's what we're testing, we should consider ourselves part of it);
// tests.h must follow suite.
#include "base/configbase.h"
#include "tests.h"

#include "base/stringutilities.h"
#include "povms/povmscpp.h"
#include "povms/povmsid.h"
#include "../../windows/pvcontinue.h"

// this must be the last file included
#include "base/povdebug.h"

using namespace povwin;

namespace povwin
{

/// The menus are not part of this program. (The texts are tested with the interface, in test_continue.cpp.)
std::string CommandPath(int) { return std::string(); }

}

namespace
{

/// A folder of its own for a test, which is the current one for as long as the test runs, with the files that the test writes into it.
class CurrentFolder
{
    public:
        CurrentFolder()
        {
            const char *dir = std::getenv("TEMP");
            m_Name = std::string(dir != nullptr ? dir : ".") + "\\povtests-" + std::to_string((long long)_getpid()) + "-continue";
            BOOST_REQUIRE(_getcwd(m_Before, sizeof(m_Before)) != nullptr);
            (void)_mkdir(m_Name.c_str());
            BOOST_REQUIRE_EQUAL(_chdir(m_Name.c_str()), 0);
        }
        ~CurrentFolder()
        {
            for (const std::string& file : m_Files)
                std::remove(file.c_str());
            (void)_chdir(m_Before);
            (void)_rmdir(m_Name.c_str());
        }
        const std::string& Name() const { return m_Name; }
        void Write(const std::string& name, const std::string& content)
        {
            m_Files.push_back(name);
            std::ofstream(name.c_str(), std::ios::binary) << content;
        }

    private:
        std::string                 m_Name;
        char                        m_Before[1024];
        std::vector<std::string>    m_Files;
};

/// What the program finds for a render of `scene.pov`; without a picture's name if `picture` is empty.
ContinueFacts Facts(const std::string& picture, bool toFile, int frames = 0)
{
    POVMS_Object options(kPOVObjectClass_RenderOptions);

    options.SetUCS2String(kPOVAttrib_InputFile, pov_base::ASCIItoUCS2String("scene.pov").c_str());
    if (!picture.empty())
        options.SetUCS2String(kPOVAttrib_OutputFile, pov_base::ASCIItoUCS2String(picture.c_str()).c_str());
    options.SetBool(kPOVAttrib_OutputToFile, toFile);
    options.SetInt(kPOVAttrib_OutputFileType, kPOVList_FileType_PNG);
    options.SetInt(kPOVAttrib_Width, 40);
    options.SetInt(kPOVAttrib_Height, 30);
    if (frames != 0)
    {
        options.SetInt(kPOVAttrib_InitialFrame, 1);
        options.SetInt(kPOVAttrib_FinalFrame, frames);
    }
    return FindUnfinished(options);
}

} // end of anonymous namespace

BOOST_AUTO_TEST_SUITE( ContinueFiles )

BOOST_AUTO_TEST_CASE( PictureThatIsWritten )
{
    CurrentFolder folder;

    ContinueFacts facts = Facts("pic.png", true);
    BOOST_CHECK_EQUAL(facts.Left, plNothing);
    BOOST_CHECK_EQUAL(facts.Finished, 0);
    BOOST_CHECK_EQUAL(facts.Name, "pic.png");

    folder.Write("pic.png", "");                                // as another program leaves it when it fails
    BOOST_CHECK_EQUAL(Facts("pic.png", true).Left, plNothing);

    folder.Write("pic.png", "a picture");
    facts = Facts("pic.png", true);
    BOOST_CHECK_EQUAL(facts.Left, plWhole);
    BOOST_CHECK_EQUAL(facts.Finished, 1);
    BOOST_CHECK_EQUAL(facts.Pictures, 1);
}

/// With -F the engine writes no picture, but one that is named and there counts as finished all the same.
BOOST_AUTO_TEST_CASE( PictureThatIsNotWritten )
{
    CurrentFolder folder;

    BOOST_CHECK_EQUAL(Facts("pic.png", false).Left, plNothing);
    folder.Write("pic.png", "");
    BOOST_CHECK_EQUAL(Facts("pic.png", false).Left, plNothing);

    folder.Write("pic.png", "a picture");
    ContinueFacts facts = Facts("pic.png", false);
    BOOST_CHECK_EQUAL(facts.Left, plWhole);
    BOOST_CHECK_EQUAL(facts.Finished, 1);
    BOOST_CHECK_EQUAL(facts.Name, "pic.png");
    BOOST_CHECK_EQUAL(Facts(folder.Name() + "\\pic.png", false).Left, plWhole);

    // the name counts as it is given: nothing is added to it for the type
    BOOST_CHECK_EQUAL(Facts("pic", false).Left, plNothing);

    // every frame of an animation has this one name
    facts = Facts("pic.png", false, 3);
    BOOST_CHECK_EQUAL(facts.Left, plWhole);
    BOOST_CHECK_EQUAL(facts.Finished, 3);
}

/// Without a picture's name nothing counts as finished, least of all the scene that the file with the blocks is named after.
BOOST_AUTO_TEST_CASE( PictureWithoutAName )
{
    CurrentFolder folder;

    folder.Write("scene.pov", "sphere { 0, 1 }");
    ContinueFacts facts = Facts("", false);
    BOOST_CHECK_EQUAL(facts.Left, plNothing);
    BOOST_CHECK_EQUAL(facts.Finished, 0);
    BOOST_CHECK_EQUAL(facts.Name, "scene.pov");

    facts = Facts(folder.Name() + "\\", false);                 // a folder alone
    BOOST_CHECK_EQUAL(facts.Left, plNothing);
    BOOST_CHECK_EQUAL(facts.Name, "scene.pov");
}

BOOST_AUTO_TEST_SUITE_END()
