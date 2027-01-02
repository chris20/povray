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

#include "base/pov_err.h"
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

/// Messages can be written to a file, and read from it, only once a context has been opened.
struct OpenContext
{
    POVMSContext context = nullptr;
    OpenContext()  { BOOST_REQUIRE_EQUAL(POVMS_OpenContext(&context), pov_base::kNoErr); }
    ~OpenContext() { POVMS_CloseContext(context); }
};

/// What is in the file of an unfinished render. Its header has 512 bytes: 28 say what it is, 4 which form it has, 12 that the size of the
/// picture follows, and 2 x 4 that size.
class StateFile
{
    public:
        std::string bytes;

        StateFile()
        {
            bytes = "POV-Ray Render State File";
            bytes.resize(28);
            bytes += "0001";
            // versions that do not know of the size leave what was in memory
            while (bytes.size() < 512)
                bytes += char(bytes.size() * 7 + 1);
        }
        StateFile(unsigned int width, unsigned int height) : StateFile()
        {
            std::string size = "Image size";
            size.resize(12);
            for (unsigned int number : { width, height })
                for (int shift = 0; shift < 32; shift += 8)
                    size += char((number >> shift) & 0xFF);
            size.resize(480);
            bytes.replace(32, 480, size);
        }

        /// Adds a block; without a number it is one that is not finished.
        StateFile& Add(int left, int top, int right, int bottom, int number = -1)
        {
            POVMS_Message msg(kPOVObjectClass_PixelData, kPOVMsgClass_ViewImage, kPOVMsgIdent_PixelBlockSet);
            msg.SetInt(kPOVAttrib_Left, left);
            msg.SetInt(kPOVAttrib_Top, top);
            msg.SetInt(kPOVAttrib_Right, right);
            msg.SetInt(kPOVAttrib_Bottom, bottom);
            if (number >= 0)
                msg.SetInt(kPOVAttrib_PixelId, number);
            msg.Write(*this);
            return *this;
        }

        bool write(const void *data, size_t size)
        {
            bytes.append(static_cast<const char *>(data), size);
            return true;
        }
};

/// What the program finds for a render of `scene.pov`; without a picture's name if `picture` is empty.
ContinueFacts Facts(const std::string& picture, bool toFile, int frames = 0, int width = 40, int height = 30)
{
    POVMS_Object options(kPOVObjectClass_RenderOptions);

    options.SetUCS2String(kPOVAttrib_InputFile, pov_base::ASCIItoUCS2String("scene.pov").c_str());
    if (!picture.empty())
        options.SetUCS2String(kPOVAttrib_OutputFile, pov_base::ASCIItoUCS2String(picture.c_str()).c_str());
    options.SetBool(kPOVAttrib_OutputToFile, toFile);
    options.SetInt(kPOVAttrib_OutputFileType, kPOVList_FileType_PNG);
    options.SetInt(kPOVAttrib_Width, width);
    options.SetInt(kPOVAttrib_Height, height);
    if (frames != 0)
    {
        options.SetInt(kPOVAttrib_InitialFrame, 1);
        options.SetInt(kPOVAttrib_FinalFrame, frames);
    }
    return FindUnfinished(options);
}

} // end of anonymous namespace

BOOST_FIXTURE_TEST_SUITE( ContinueFiles, OpenContext )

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

/// The finished blocks of a picture can lie where those of a picture of another size do. So the size counts that the file names.
BOOST_AUTO_TEST_CASE( SizeThatTheFileNames )
{
    CurrentFolder folder;

    // the first row of a picture with 2 x 3 blocks
    folder.Write("pic.pov-state", StateFile(40, 70).Add(0, 0, 31, 31, 0).Add(32, 0, 39, 31, 1).bytes);
    ContinueFacts facts = Facts("pic.png", true, 0, 40, 70);
    BOOST_CHECK_EQUAL(facts.Left, plPart);
    BOOST_CHECK_EQUAL(facts.Percent, 33);
    for (int height : { 80, 69, 71, 70 + 256 })
    {
        BOOST_TEST_CONTEXT("40 x " << height)
        {
            facts = Facts("pic.png", true, 0, 40, height);
            BOOST_CHECK_EQUAL(facts.Left, plOther);
            BOOST_CHECK_EQUAL(facts.BegunWidth, 40);
            BOOST_CHECK_EQUAL(facts.BegunHeight, 70);
        }
    }

    // a single block would fit into a wider picture as well
    folder.Write("pic.pov-state", StateFile(40 + 65536, 70).Add(0, 0, 31, 31, 0).bytes);
    facts = Facts("pic.png", true, 0, 40, 70);
    BOOST_CHECK_EQUAL(facts.Left, plOther);
    BOOST_CHECK_EQUAL(facts.BegunWidth, 40 + 65536);

    // pixels of a block that is not finished are a part of the picture, too: the engine refuses them for another size
    folder.Write("pic.pov-state", StateFile(40, 70).Add(0, 0, 31, 31).bytes);
    BOOST_CHECK_EQUAL(Facts("pic.png", true, 0, 40, 80).Left, plOther);
    BOOST_CHECK_EQUAL(Facts("pic.png", true, 0, 40, 70).Left, plNothing);
}

/// The engine begins a new file if nothing has been rendered yet, whatever size the old one is for.
BOOST_AUTO_TEST_CASE( HeaderAlone )
{
    CurrentFolder folder;

    folder.Write("pic.pov-state", StateFile(40, 70).bytes);
    BOOST_CHECK_EQUAL(Facts("pic.png", true, 0, 40, 80).Left, plNothing);
    BOOST_CHECK_EQUAL(Facts("pic.png", true, 0, 40, 70).Left, plNothing);
}

/// A file of an earlier version does not name a size. Then the blocks alone have to tell.
BOOST_AUTO_TEST_CASE( FileWithoutASize )
{
    CurrentFolder folder;

    folder.Write("pic.pov-state", StateFile().Add(0, 0, 31, 31, 0).Add(32, 0, 39, 31, 1).bytes);
    ContinueFacts facts = Facts("pic.png", true, 0, 40, 70);
    BOOST_CHECK_EQUAL(facts.Left, plPart);
    BOOST_CHECK_EQUAL(facts.BegunWidth, 0);
    BOOST_CHECK_EQUAL(Facts("pic.png", true, 0, 40, 80).Left, plPart);
    BOOST_CHECK_EQUAL(Facts("pic.png", true, 0, 48, 70).Left, plOther);
    BOOST_CHECK_EQUAL(Facts("pic.png", true, 0, 40, 30).Left, plOther);
}

BOOST_AUTO_TEST_SUITE_END()
