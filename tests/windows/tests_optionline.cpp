//******************************************************************************
///
/// @file tests/windows/tests_optionline.cpp
///
/// Unit tests for the line of options and the fields of the window Picture Settings that stand for it (windows/pvoptline.cpp).
/// They are here and not with the tests of the interface because the line's words are understood by the real parser.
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

#include "../../windows/pvoptline.h"

// this must be the last file included
#include "base/povdebug.h"

using namespace povwin;

namespace
{

/// An INI file in the folder for temporary files, for as long as a test runs.
class TestFile
{
    public:
        TestFile(const char *name, const std::string& content)
        {
            const char *dir = std::getenv("TEMP");
            m_Name = std::string(dir != nullptr ? dir : ".") + "\\povtests-" + std::to_string((long long)_getpid()) + "-" + name;
            std::ofstream(m_Name.c_str(), std::ios::binary) << content;
        }
        ~TestFile() { std::remove(m_Name.c_str()); }
        const std::string& Name() const { return m_Name; }

    private:
        std::string m_Name;
};

/// A folder of its own for a test, with the files that the test writes into it.
class TestFolder
{
    public:
        TestFolder()
        {
            const char *dir = std::getenv("TEMP");
            m_Name = std::string(dir != nullptr ? dir : ".") + "\\povtests-" + std::to_string((long long)_getpid()) + "-folder";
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

/// The words of a line with a bar between them.
std::string Words(const std::string& line)
{
    std::string s;
    for (const std::string& word : OptionLine(line).Words())
        s += (s.empty() ? "" : " | ") + word;
    return s;
}

/// The settings as "Name=value", in the order of their names.
std::string Text(const RenderSettings& settings)
{
    std::string s;
    for (const RenderSettings::value_type& setting : settings)
        s += (s.empty() ? "" : " ") + setting.first + "=" + setting.second;
    return s;
}

std::string Settings(const std::string& line) { return Text(OptionLine(line).Settings()); }

std::string Replaced(const std::string& line, const std::vector<std::string>& names, const std::vector<std::string>& words)
{
    OptionLine l(line);
    l.Replace(names, words);
    return l.Text();
}

/// What files and a line say together.
PictureFields Fields(const RenderFiles& files, const std::string& line)
{
    std::string error;
    const PictureFields fields = FieldsOfSettings(ReadRenderSettings(files, line, error));
    BOOST_CHECK_EQUAL(error, "");
    return fields;
}

/// The line after a change in the window: the fields are as the files and the line give them, and then `change` is made.
template<class Change>
std::string Changed(PictureFieldGroup group, const RenderFiles& files, const std::string& line, Change change)
{
    PictureFields fields = Fields(files, line);
    change(fields);
    BOOST_CHECK_EQUAL(FieldsWrong(group, fields), "");
    OptionLine l(line);
    FieldsIntoLine(group, fields, files, l);
    return l.Text();
}

const RenderFiles kNoFiles;

} // end of anonymous namespace

BOOST_AUTO_TEST_SUITE( OptionLineTests )

    //--------------------------------------------------------------------------
    BOOST_AUTO_TEST_CASE( LineWords )
    {
        BOOST_CHECK_EQUAL(Words(""), "");
        BOOST_CHECK_EQUAL(Words("  \t "), "");
        BOOST_CHECK_EQUAL(Words("+W800 +H600"), "+W800 | +H600");
        BOOST_CHECK_EQUAL(Words("  +W800\t -A  "), "+W800 | -A");
        BOOST_CHECK_EQUAL(Words("+I\"a b.pov\" +A0.3"), "+I\"a b.pov\" | +A0.3");
        BOOST_CHECK_EQUAL(Words("+I'a \"b.pov' -D"), "+I'a \"b.pov' | -D");
        BOOST_CHECK_EQUAL(Words("+I\"a b.pov\"+W800"), "+I\"a b.pov\" | +W800");
        BOOST_CHECK_EQUAL(Words("Width=800 Output_File_Name=\"my pic.png\" +R4"), "Width=800 | Output_File_Name=\"my pic.png\" | +R4");
        BOOST_CHECK_EQUAL(Words("\"C:\\My Files\\a.ini[big size]\" +R4"), "\"C:\\My Files\\a.ini[big size]\" | +R4");
        BOOST_CHECK_EQUAL(Words("scene.pov a.ini[x] inc\\"), "scene.pov | a.ini[x] | inc\\");
        BOOST_CHECK_EQUAL(Words("Declare=x=5 +KFF10"), "Declare=x=5 | +KFF10");
        BOOST_CHECK_EQUAL(Words("/W800 /H600"), "/W800 | /H600");
        // what POV-Ray cannot read is a word too, and those behind it are still seen
        BOOST_CHECK_EQUAL(Words("nonsense=1 +W800"), "nonsense=1 | +W800");
        BOOST_CHECK_EQUAL(Words("+W800;x"), "+W800 | ; | x");
        BOOST_CHECK_EQUAL(Words("+O\"no end"), "+O\"no end");
        BOOST_CHECK_EQUAL(Words("\""), "\"");
        BOOST_CHECK_EQUAL(Words("+"), "+");
    }

    //--------------------------------------------------------------------------
    BOOST_AUTO_TEST_CASE( LineSettings )
    {
        BOOST_CHECK_EQUAL(Settings(""), "");
        BOOST_CHECK_EQUAL(Settings("+W800 -H600"), "Height=600 Width=800");
        BOOST_CHECK_EQUAL(Settings("+A0.1"), "Antialias=On Antialias_Threshold=0.1");
        BOOST_CHECK_EQUAL(Settings("+A0.1 -A"), "Antialias=Off Antialias_Threshold=0.1");
        BOOST_CHECK_EQUAL(Settings("width=5 WIDTH=6"), "Width=6");
        BOOST_CHECK_EQUAL(Settings("+FJ -F"), "Output_File_Type=J Output_To_File=Off");
        BOOST_CHECK_EQUAL(Settings("+O\"my pic.png\""), "Output_File_Name=my pic.png");
        // an INI file named in the line is not read, whether it is there or not
        BOOST_CHECK_EQUAL(Settings("+W800 nowhere.ini +H600"), "Height=600 Width=800");
        // words POV-Ray cannot read set nothing
        BOOST_CHECK_EQUAL(Settings("+W800 +ZAP nonsense=1 +H600"), "Height=600 Width=800");
    }

    //--------------------------------------------------------------------------
    // The line read word by word says the same as the line read by POV-Ray in one go.
    BOOST_AUTO_TEST_CASE( LineIsReadAsPovrayReadsIt )
    {
        static const char *const kWords[] = {
            "+W800", "-H600", "+A0.3", "-A", "+A", "+FN16", "+FJ", "-F", "+O\"my pic.png\"", "+Oout.png", "Width=320", "Height=\"200\"",
            "Antialias=Off", "Antialias_Threshold=0.05", "\"scene one.pov\"", "scene.pov", "+Iother.pov", "+KFF30", "+KI0.5", "+SC0.25",
            "+EC0.75", "+EC40", "Declare=a=1", "Final_Frame=12", "+C", "-C", "+SF2", "+EF0.5", "Output_File_Name='a b.png'",
            "+L\"c:\\inc dir\"", "dir\\", "+D", "-D", "+P", "Cyclic_Animation=on", "+KC", "/Q9", "+RTR", "+RTRF30", "+UA", "Bits_Per_Color=8" };
        unsigned long random = 20261230;
        int different = 0;
        for (int n = 0; n < 4000; ++n)
        {
            std::string line;
            for (int i = 0; i < n % 9; ++i)
            {
                random = random * 1103515245UL + 12345UL;
                const std::string word = kWords[(random >> 16) % (sizeof(kWords) / sizeof(kWords[0]))];
                const bool quoted = !line.empty() && (line.back() == '"' || line.back() == '\'');
                static const char *const kSpaces[] = { " ", "  ", "\t", "" };
                line += kSpaces[(random >> 8) % (quoted ? 4 : 3)];
                line += word;
            }
            std::string error;
            const std::string whole = Text(ReadRenderSettings(kNoFiles, line, error));
            if (error != "" || whole != Settings(line))
            {
                if (++different <= 5)
                    BOOST_ERROR("[" << line << "]\n  POV-Ray: " << whole << " " << error << "\n  by word: " << Settings(line));
            }
        }
        BOOST_CHECK_EQUAL(different, 0);
    }

    //--------------------------------------------------------------------------
    BOOST_AUTO_TEST_CASE( LineReplace )
    {
        const std::vector<std::string> size = { "Width", "Height" };
        BOOST_CHECK_EQUAL(Replaced("", size, { "+W800", "+H600" }), "+W800 +H600");
        BOOST_CHECK_EQUAL(Replaced("+R4", size, { "+W800", "+H600" }), "+R4 +W800 +H600");
        BOOST_CHECK_EQUAL(Replaced("+R4  ", size, { "+W800" }), "+R4 +W800");
        // in the place of the first, and the rest stays as it was typed
        BOOST_CHECK_EQUAL(Replaced("-J  +W1000 +R4   +H700 +A", size, { "+W800", "+H600" }), "-J  +W800 +H600 +R4   +A");
        BOOST_CHECK_EQUAL(Replaced("Width=1000 +R4", size, { "+W800", "+H600" }), "+W800 +H600 +R4");
        // none in their place
        BOOST_CHECK_EQUAL(Replaced("-J +W1000 +H700 +A", size, {}), "-J +A");
        BOOST_CHECK_EQUAL(Replaced("+W1000 +H700", size, {}), "");
        BOOST_CHECK_EQUAL(Replaced("+W1000 +A", size, {}), "+A");
        BOOST_CHECK_EQUAL(Replaced("+A +W1000", size, {}), "+A");
        BOOST_CHECK_EQUAL(Replaced("  -J  +A ", size, {}), "  -J  +A ");
        // all that set it, however they are written
        BOOST_CHECK_EQUAL(Replaced("+W1 +R4 width=2 +W3", size, { "+W4" }), "+W4 +R4");
        // words that stood together without a space do not grow into one
        BOOST_CHECK_EQUAL(Replaced("+I\"a b.pov\"+W800\"c.pov\"", size, {}), "+I\"a b.pov\"+W800\"c.pov\"");  // (`+W800"c.pov"` is one word, and an error)
        BOOST_CHECK_EQUAL(Replaced("+I\"a b.pov\"+W800 +R4", size, {}), "+I\"a b.pov\" +R4");
        BOOST_CHECK_EQUAL(Replaced("+I\"a b.pov\"+W800", size, { "+W5" }), "+I\"a b.pov\" +W5");
        // behind an INI file of the line, which might set the same again
        BOOST_CHECK_EQUAL(Replaced("+W1000 my.ini +R4", size, { "+W800" }), "my.ini +R4 +W800");
        BOOST_CHECK_EQUAL(Replaced("my.ini +W1000 +R4", size, { "+W800" }), "my.ini +W800 +R4");
        BOOST_CHECK_EQUAL(Replaced("+W1000 Include_Ini=my.ini +R4", size, { "+W800" }), "Include_Ini=my.ini +R4 +W800");
        // one word for two settings
        BOOST_CHECK_EQUAL(Replaced("+A0.1 +R4", { "Antialias", "Antialias_Threshold" }, { "-A" }), "-A +R4");
        BOOST_CHECK_EQUAL(Replaced("+A0.1 +R4", { "Antialias_Threshold" }, {}), "+R4");
    }

    //--------------------------------------------------------------------------
    BOOST_AUTO_TEST_CASE( FilesAndLine )
    {
        const TestFile a("a.ini", "Width=100\nHeight=50\n[big]\nWidth=2000\nAntialias=On\n[other]\nWidth=7\n");
        const TestFile b("b.ini", "+H60\nOutput_File_Name=\"my pic.png\"\n");
        std::string error;
        BOOST_CHECK_EQUAL(Text(ReadRenderSettings({ a.Name() }, "", error)), "Height=50 Width=100");
        BOOST_CHECK_EQUAL(error, "");
        BOOST_CHECK_EQUAL(Text(ReadRenderSettings({ a.Name() + "[big]", b.Name() }, "", error)),
                          "Antialias=On Height=60 Output_File_Name=my pic.png Width=2000");
        BOOST_CHECK_EQUAL(error, "");
        BOOST_CHECK_EQUAL(Text(ReadRenderSettings({ a.Name(), b.Name() }, "+W5", error)), "Height=60 Output_File_Name=my pic.png Width=5");
        BOOST_CHECK_EQUAL(error, "");
        // an INI file that the line names counts at its place
        BOOST_CHECK_EQUAL(ReadRenderSettings(kNoFiles, "+W5 \"" + a.Name() + "\" +H6", error)["Width"], "100");
        BOOST_CHECK_EQUAL(error, "");
        BOOST_CHECK_EQUAL(ReadRenderSettings(kNoFiles, "+W5 \"" + a.Name() + "\" +H6", error)["Height"], "6");

        // what cannot be read: what comes before it holds
        BOOST_CHECK_EQUAL(Text(ReadRenderSettings({ a.Name() }, "+W5 +ZAP +H6", error)), "Height=50 Width=5");
        BOOST_CHECK(error.find("ZAP") != std::string::npos);
        BOOST_CHECK_EQUAL(Text(ReadRenderSettings({ a.Name(), "nowhere.ini" }, "+W5", error)), "Height=50 Width=5");
        BOOST_CHECK(error.find("nowhere.ini") != std::string::npos);
        // the text for the window is one sentence, not a paragraph
        ReadRenderSettings(kNoFiles, "+W800 +ZAP", error);
        BOOST_CHECK(error.find('\n') == std::string::npos);
        BOOST_CHECK(error.size() < 120);
        ReadRenderSettings(kNoFiles, "+W800 nonsense=5", error);
        BOOST_CHECK(error.find("nonsense=5") != std::string::npos);
        BOOST_CHECK(error.find('\n') == std::string::npos);
    }

    //--------------------------------------------------------------------------
    // What is probably a mistake and does not keep POV-Ray from using the settings is said too, but not in place of what stops it.
    BOOST_AUTO_TEST_CASE( Remarks )
    {
        const TestFile a("a.ini", "Width=100\n[big]\nWidth=2000\n");
        const TestFile spaces("spaces.ini", "Output_File_Name=my pic.png\nHeight=60\n");
        std::string error;
        BOOST_CHECK_EQUAL(Text(ReadRenderSettings({ a.Name() + "[huge]" }, "+H5", error)), "Height=5 Width=100");
        BOOST_CHECK_MESSAGE(error.find("no section 'huge'") != std::string::npos, "says: " << error);
        BOOST_CHECK_EQUAL(Text(ReadRenderSettings({ spaces.Name() }, "", error)), "Height=60 Output_File_Name=my pic.png");
        BOOST_CHECK_MESSAGE(error.find("unquoted") != std::string::npos, "says: " << error);
        BOOST_CHECK(error.find('\n') == std::string::npos);
        BOOST_CHECK_EQUAL(Text(ReadRenderSettings(kNoFiles, "+W5 Buffer_Size=64 +H6", error)), "Height=6 Width=5");
        BOOST_CHECK_MESSAGE(error.find("Buffer_Size") != std::string::npos, "says: " << error);

        ReadRenderSettings({ a.Name() + "[huge]" }, "+W5 +ZAP", error);
        BOOST_CHECK_MESSAGE(error.find("ZAP") != std::string::npos, "says: " << error);
        ReadRenderSettings({ a.Name() }, "", error);
        BOOST_CHECK_EQUAL(error, "");
    }

    //--------------------------------------------------------------------------
    BOOST_AUTO_TEST_CASE( FilesOfTheNextRender )
    {
        TestFolder folder;
        const std::string scene = folder.Name() + "\\a scene.pov";
        const std::string defaults = folder.Write("defaults.ini", "Width=1\nHeight=1\n");

        // what is not there is not read
        RenderFiles files = FilesOfRender(folder.Name() + "\\nowhere.ini", "", "[800x600]", scene);
        BOOST_CHECK_EQUAL(files.Defaults + "|" + files.Preset + "|" + files.Beside + "|" + files.Source, "|||");
        // a preset file is asked for: the render fails if it is not there, and says so
        files = FilesOfRender(defaults, "C:\\sizes.ini", "[800x600]", scene);
        BOOST_CHECK_EQUAL(files.Defaults, defaults);
        BOOST_CHECK_EQUAL(files.Preset, "C:\\sizes.ini[800x600]");
        BOOST_CHECK_EQUAL(FilesOfRender("", "C:\\sizes.ini", "", scene).Preset, "C:\\sizes.ini");
        // the name of a folder is no preset file
        BOOST_CHECK_EQUAL(FilesOfRender("", "C:\\sizes\\", "[800x600]", scene).Preset, "");
        BOOST_CHECK_EQUAL(FilesOfRender("", "C:/sizes/", "[800x600]", scene).Preset, "");

        // povray.ini in the folder of the scene
        const std::string beside = folder.Write("povray.ini", "Width=2\n");
        BOOST_CHECK_EQUAL(FilesOfRender("", "", "", scene).Beside, beside);
        BOOST_CHECK_EQUAL(FilesOfRender("", "", "", scene).Source, "");
        BOOST_CHECK_EQUAL(FilesOfRender("", "", "", "").Beside, "");
        // an INI file as the file to render
        const std::string film = folder.Name() + "\\film.Ini";
        BOOST_CHECK_EQUAL(FilesOfRender("", "", "", film).Source, film);
        BOOST_CHECK_EQUAL(FilesOfRender("", "", "", film).Beside, beside);
        BOOST_CHECK_EQUAL(FilesOfRender("", "", "", folder.Name() + "\\ini").Source, "");
        BOOST_CHECK_EQUAL(FilesOfRender("", "", "", folder.Name() + "\\a.ini\\scene.pov").Source, "");

        // they are read in this order, and the last one counts
        const std::string sizes = folder.Write("sizes.ini", "[small]\nWidth=3\nHeight=3\nAntialias=On\n");
        const std::string source = folder.Write("source.ini", "Width=4\n");
        std::string error;
        BOOST_CHECK_EQUAL(Text(ReadRenderSettings(FilesOfRender(defaults, sizes, "[small]", source), "+R5", error)),
                          "Antialias=On Antialias_Depth=5 Height=3 Width=4");
        BOOST_CHECK_EQUAL(Text(ReadRenderSettings(FilesOfRender(defaults, sizes, "[small]", scene), "", error)), "Antialias=On Height=3 Width=2");
        BOOST_CHECK_EQUAL(error, "");
    }

BOOST_AUTO_TEST_SUITE_END()

BOOST_AUTO_TEST_SUITE( PictureSettings )

    //--------------------------------------------------------------------------
    // Without any option the fields show what POV-Ray does by itself.
    BOOST_AUTO_TEST_CASE( Defaults )
    {
        const PictureFields f = Fields(kNoFiles, "");
        BOOST_CHECK_EQUAL(f.Width + "x" + f.Height, "160x120");
        BOOST_CHECK(!f.Smooth);
        BOOST_CHECK_EQUAL(f.Threshold, "0.3");
        BOOST_CHECK_EQUAL(f.FileType, 'N');
        BOOST_CHECK_EQUAL(f.Folder + "|" + f.FileName, "|");
        BOOST_CHECK(!f.Part);
        BOOST_CHECK_EQUAL(f.Left + " " + f.Top + " " + f.Right + " " + f.Bottom, "0 0 1 1");
        BOOST_CHECK(!f.Continue);
        BOOST_CHECK_EQUAL(f.FirstNumber + " " + f.Pictures, "1 1");
        BOOST_CHECK_EQUAL(f.FirstClock + " " + f.LastClock, "0 1");
        BOOST_CHECK(!f.Some);
        BOOST_CHECK_EQUAL(f.SomeFrom + " " + f.SomeTo, "1 1");
        BOOST_CHECK(!f.Loop);
        for (int g = 0; g < pfCount; ++g)
            BOOST_CHECK_EQUAL(FieldsWrong(PictureFieldGroup(g), f), "");
    }

    //--------------------------------------------------------------------------
    BOOST_AUTO_TEST_CASE( FromOptions )
    {
        PictureFields f = Fields(kNoFiles, "+W800 +H600 +A0.1 +C +KC");
        BOOST_CHECK_EQUAL(f.Width + "x" + f.Height, "800x600");
        BOOST_CHECK(f.Smooth);
        BOOST_CHECK_EQUAL(f.Threshold, "0.1");
        BOOST_CHECK(f.Continue);
        BOOST_CHECK(f.Loop);
        BOOST_CHECK(!Fields(kNoFiles, "+A0.1 -A").Smooth);

        BOOST_CHECK_EQUAL(Fields(kNoFiles, "+FJ").FileType, 'J');
        BOOST_CHECK_EQUAL(int(Fields(kNoFiles, "+FJ -F").FileType), 0);
        BOOST_CHECK_EQUAL(Fields(kNoFiles, "+FS").FileType, 'B');      // the system's own type is BMP on Windows

        f = Fields(kNoFiles, "+O\"C:\\my pics\\a b.png\"");
        BOOST_CHECK_EQUAL(f.Folder + "|" + f.FileName, "C:\\my pics\\|a b.png");
        f = Fields(kNoFiles, "+Oout/");
        BOOST_CHECK_EQUAL(f.Folder + "|" + f.FileName, "out/|");
        f = Fields(kNoFiles, "+Ofile.png");
        BOOST_CHECK_EQUAL(f.Folder + "|" + f.FileName, "|file.png");

        f = Fields(kNoFiles, "+SC0.25 +EC0.75");
        BOOST_CHECK(f.Part);
        BOOST_CHECK_EQUAL(f.Left + " " + f.Top + " " + f.Right + " " + f.Bottom, "0.25 0 0.75 1");
        // the whole picture is no part, in both ways to say it
        BOOST_CHECK(!Fields(kNoFiles, "+SC0 +SR0 +EC1 +ER1").Part);
        BOOST_CHECK(!Fields(kNoFiles, "+W800 +H600 +SC1 +SR1 +EC800 +ER600").Part);
        BOOST_CHECK(Fields(kNoFiles, "+W800 +H600 +SC1 +SR1 +EC800 +ER599").Part);

        f = Fields(kNoFiles, "+KFI0 +KFF29 +KI2 +KF5.5");
        BOOST_CHECK_EQUAL(f.FirstNumber + " " + f.Pictures, "0 30");
        BOOST_CHECK_EQUAL(f.FirstClock + " " + f.LastClock, "2 5.5");
        BOOST_CHECK_EQUAL(f.SomeFrom + " " + f.SomeTo, "0 29");
        BOOST_CHECK(!f.Some);
        BOOST_CHECK_EQUAL(Fields(kNoFiles, "+KFI5 +KFF2").Pictures, "1");        // as POV-Ray takes it

        f = Fields(kNoFiles, "+KFF30 +SF5 +EF10");
        BOOST_CHECK(f.Some);
        BOOST_CHECK_EQUAL(f.SomeFrom + " " + f.SomeTo, "5 10");
        BOOST_CHECK(Fields(kNoFiles, "+KFF30 +SF5").Some);
        BOOST_CHECK_EQUAL(Fields(kNoFiles, "+KFF30 +SF5").SomeTo, "30");
        BOOST_CHECK(!Fields(kNoFiles, "+KFF30 +SF1 +EF30").Some);
        BOOST_CHECK(Fields(kNoFiles, "+KFF30 +SF0.5").Some);
        BOOST_CHECK_EQUAL(Fields(kNoFiles, "+KFF30 Subset_Start_Frame=0.5").SomeFrom, "0.5");
    }

    //--------------------------------------------------------------------------
    // The name of the picture is shown as the line has to give it. In a file, `~/` and variables are replaced, and a `$` or a `%` that would
    // start a variable is written twice; in the line these two are characters like any other.
    BOOST_AUTO_TEST_CASE( NamesOfPictures )
    {
        for (const std::string name : { "a$b.png", "a$$b.png", "${b}.png", "100% $5.png", "%TEMP%.png", "%%TEMP%.png", "a%20b%20c.png", "~x.png" })
        {
            const std::string option = "+O\"" + name + "\"";
            PictureFields f = Fields(kNoFiles, option);
            BOOST_CHECK_EQUAL(f.Folder + "|" + f.FileName, "|" + name);
            // so it stays the same when only its folder changes
            const std::string changed = Changed(pfFileName, kNoFiles, option, [](PictureFields& f) { f.Folder = "pics"; });
            f = Fields(kNoFiles, changed);
            BOOST_CHECK_EQUAL(f.Folder + "|" + f.FileName, "pics\\|" + name);
        }

        const std::string home = std::getenv("USERPROFILE");
        BOOST_CHECK_EQUAL(Fields(kNoFiles, "+O~\\pics\\a.png").Folder, home + "\\pics\\");

        (void)_putenv_s("POVTESTS_WORD", "my word");
        const TestFile file("names.ini", "[home]\nOutput_File_Name=\"~/pics/a.png\"\n"
                                         "[variables]\nOutput_File_Name=\"$POVTESTS_WORD/%POVTESTS_WORD%.png\"\n"
                                         "[signs]\nOutput_File_Name=\"$$POVTESTS_WORD/%%POVTESTS_WORD%.png\"\n");
        PictureFields f = Fields({ "", file.Name() + "[home]" }, "");
        BOOST_CHECK_EQUAL(f.Folder + "|" + f.FileName, home + "/pics/|a.png");
        f = Fields({ "", file.Name() + "[variables]" }, "");
        BOOST_CHECK_EQUAL(f.Folder + "|" + f.FileName, "my word/|my word.png");
        const RenderFiles signs("", file.Name() + "[signs]");
        f = Fields(signs, "");
        BOOST_CHECK_EQUAL(f.Folder + "|" + f.FileName, "$POVTESTS_WORD/|%POVTESTS_WORD%.png");
        // another name in the same folder, and back to what the file says
        BOOST_CHECK_EQUAL(Changed(pfFileName, signs, "", [](PictureFields& f) { f.FileName = "b.png"; }), "+O$POVTESTS_WORD/b.png");
        BOOST_CHECK_EQUAL(Changed(pfFileName, signs, "+Ob.png", [](PictureFields& f) { f.Folder = "$POVTESTS_WORD/"; f.FileName = "%POVTESTS_WORD%.png"; }), "");
        (void)_putenv_s("POVTESTS_WORD", "");
    }

    //--------------------------------------------------------------------------
    // A change writes the option, and takes it out again when the files alone say the same.
    BOOST_AUTO_TEST_CASE( ChangesInTheLine )
    {
        const TestFile preset("preset.ini", "Width=800\nHeight=600\nAntialias=On\nAntialias_Threshold=0.3\n");
        const RenderFiles files = { preset.Name() };

        // size: always both, so that another preset does not change one of them
        BOOST_CHECK_EQUAL(Changed(pfSize, files, "", [](PictureFields& f) { f.Width = "1200"; }), "+W1200 +H600");
        BOOST_CHECK_EQUAL(Changed(pfSize, files, "+W1200 +H600", [](PictureFields& f) { f.Width = "800"; }), "");
        BOOST_CHECK_EQUAL(Changed(pfSize, files, "-J +W1000 +H700 +R4", [](PictureFields& f) { f.Width = "1200"; f.Height = "900"; }),
                          "-J +W1200 +H900 +R4");
        BOOST_CHECK_EQUAL(Changed(pfSize, kNoFiles, "", [](PictureFields& f) { f.Width = "0800"; }), "+W800 +H120");

        // smooth edges
        BOOST_CHECK_EQUAL(Changed(pfSmooth, files, "", [](PictureFields& f) { f.Smooth = false; }), "-A");
        BOOST_CHECK_EQUAL(Changed(pfSmooth, files, "-A", [](PictureFields& f) { f.Smooth = true; }), "");
        BOOST_CHECK_EQUAL(Changed(pfSmooth, files, "-A +R4", [](PictureFields& f) { f.Smooth = true; f.Threshold = "0,05"; }), "+A0.05 +R4");
        BOOST_CHECK_EQUAL(Changed(pfSmooth, files, "", [](PictureFields& f) { f.Threshold = "0.30"; }), "");
        BOOST_CHECK_EQUAL(Changed(pfSmooth, kNoFiles, "", [](PictureFields& f) { f.Smooth = true; }), "+A0.3");
        BOOST_CHECK_EQUAL(Changed(pfSmooth, kNoFiles, "+A0.3", [](PictureFields& f) { f.Smooth = false; }), "");

        // the file
        BOOST_CHECK_EQUAL(Changed(pfFileType, files, "", [](PictureFields& f) { f.FileType = 'J'; }), "+FJ");
        BOOST_CHECK_EQUAL(Changed(pfFileType, files, "+FJ", [](PictureFields& f) { f.FileType = 'N'; }), "");
        BOOST_CHECK_EQUAL(Changed(pfFileType, files, "+FN16", [](PictureFields& f) { f.FileType = 0; }), "-F");
        BOOST_CHECK_EQUAL(Changed(pfFileType, files, "-F", [](PictureFields& f) { f.FileType = 'E'; }), "+FE");
        BOOST_CHECK_EQUAL(Changed(pfFileName, files, "", [](PictureFields& f) { f.FileName = "x.png"; }), "+Ox.png");
        BOOST_CHECK_EQUAL(Changed(pfFileName, files, "", [](PictureFields& f) { f.FileName = "a b.png"; }), "+O\"a b.png\"");
        BOOST_CHECK_EQUAL(Changed(pfFileName, files, "", [](PictureFields& f) { f.FileName = "it's.png"; }), "+O\"it's.png\"");
        BOOST_CHECK_EQUAL(Changed(pfFileName, files, "", [](PictureFields& f) { f.Folder = "C:\\pics"; }), "+OC:\\pics\\");
        BOOST_CHECK_EQUAL(Changed(pfFileName, files, "", [](PictureFields& f) { f.Folder = "C:\\my pics\\"; f.FileName = "a[1].png"; }),
                          "+O\"C:\\my pics\\a[1].png\"");
        BOOST_CHECK_EQUAL(Changed(pfFileName, files, "+O\"a b.png\"", [](PictureFields& f) { f.FileName = ""; }), "");

        // a part
        BOOST_CHECK_EQUAL(Changed(pfPart, files, "", [](PictureFields& f) { f.Part = true; f.Left = f.Top = "0.25"; f.Right = "0.75"; }),
                          "+SC0.25 +SR0.25 +EC0.75 +ER1");
        BOOST_CHECK_EQUAL(Changed(pfPart, files, "+SC0.25 +SR0.25 +EC0.75 +ER1", [](PictureFields& f) { f.Part = false; }), "");
        BOOST_CHECK_EQUAL(Changed(pfPart, files, "", [](PictureFields& f) { f.Part = true; }), "");        // still the whole picture
        BOOST_CHECK_EQUAL(Changed(pfContinue, files, "", [](PictureFields& f) { f.Continue = true; }), "+C");
        BOOST_CHECK_EQUAL(Changed(pfContinue, files, "+C", [](PictureFields& f) { f.Continue = false; }), "");

        // animation
        BOOST_CHECK_EQUAL(Changed(pfPictures, files, "", [](PictureFields& f) { f.Pictures = "30"; }), "+KFF30");
        BOOST_CHECK_EQUAL(Changed(pfPictures, files, "+KFF30", [](PictureFields& f) { f.Pictures = "1"; }), "");
        BOOST_CHECK_EQUAL(Changed(pfPictures, files, "+KFI0 +R4 +KFF29", [](PictureFields& f) { f.Pictures = "60"; }), "+KFI0 +KFF59 +R4");
        BOOST_CHECK_EQUAL(Changed(pfClock, files, "", [](PictureFields& f) { f.LastClock = "2"; }), "+KI0 +KF2");
        BOOST_CHECK_EQUAL(Changed(pfClock, files, "+KI0 +KF2", [](PictureFields& f) { f.LastClock = "1"; }), "");
        BOOST_CHECK_EQUAL(Changed(pfClock, files, "", [](PictureFields& f) { f.FirstClock = "-0,5"; }), "+KI-0.5 +KF1");
        BOOST_CHECK_EQUAL(Changed(pfSome, files, "+KFF30", [](PictureFields& f) { f.Some = true; f.SomeFrom = "5"; f.SomeTo = "10"; }),
                          "+KFF30 +SF5 +EF10");
        BOOST_CHECK_EQUAL(Changed(pfSome, files, "+KFF30 +SF5 +EF10", [](PictureFields& f) { f.Some = false; }), "+KFF30");
        BOOST_CHECK_EQUAL(Changed(pfLoop, files, "", [](PictureFields& f) { f.Loop = true; }), "+KC");
        BOOST_CHECK_EQUAL(Changed(pfLoop, files, "+KC", [](PictureFields& f) { f.Loop = false; }), "");
    }

    //--------------------------------------------------------------------------
    // Where a file sets it, switching it off needs a word of its own.
    BOOST_AUTO_TEST_CASE( ChangesAgainstAFile )
    {
        const TestFile ini("film.ini",
            "Width=800\nHeight=600\nFinal_Frame=10\nInitial_Clock=3\nSubset_Start_Frame=2\nSubset_End_Frame=4\nCyclic_Animation=On\n"
            "Continue_Trace=On\nStart_Column=0.5\nOutput_File_Name=\"film.png\"\nOutput_To_File=Off\n");
        const RenderFiles files = { ini.Name() };

        BOOST_CHECK_EQUAL(Changed(pfPictures, files, "", [](PictureFields& f) { f.Pictures = "1"; }), "+KFF1");
        BOOST_CHECK_EQUAL(Changed(pfSome, files, "", [](PictureFields& f) { f.Some = false; }), "+SF1 +EF10");
        BOOST_CHECK(!Fields(files, "+SF1 +EF10").Some);
        BOOST_CHECK_EQUAL(Changed(pfLoop, files, "", [](PictureFields& f) { f.Loop = false; }), "-KC");
        BOOST_CHECK_EQUAL(Changed(pfContinue, files, "", [](PictureFields& f) { f.Continue = false; }), "-C");
        BOOST_CHECK_EQUAL(Changed(pfPart, files, "", [](PictureFields& f) { f.Part = false; }), "+SC0 +SR0 +EC1 +ER1");
        BOOST_CHECK(!Fields(files, "+SC0 +SR0 +EC1 +ER1").Part);
        BOOST_CHECK_EQUAL(Changed(pfClock, files, "", [](PictureFields& f) { f.FirstClock = "0"; f.LastClock = "4"; }), "+KI0 +KF4");
        BOOST_CHECK_EQUAL(Changed(pfFileType, files, "", [](PictureFields& f) { f.FileType = 'N'; }), "+FN");
        // the scene's own name again; there is no switch for an empty name
        BOOST_CHECK_EQUAL(Changed(pfFileName, files, "", [](PictureFields& f) { f.FileName = ""; }), "Output_File_Name=\"\"");
        BOOST_CHECK_EQUAL(Fields(files, "Output_File_Name=\"\"").Folder + "|" + Fields(files, "Output_File_Name=\"\"").FileName, "|");
    }

    //--------------------------------------------------------------------------
    BOOST_AUTO_TEST_CASE( FieldsThatCannotBeUsed )
    {
        const PictureFields good = Fields(kNoFiles, "+W800 +H600 +KFF30");
        PictureFields f = good;
        for (const char *width : { "", " ", "0", "-5", "abc", "12.5", "99999999999", "8oo" })
        {
            f.Width = width;
            BOOST_CHECK_MESSAGE(FieldsWrong(pfSize, f) != "", "width [" << width << "]");
        }
        f = good;
        for (const char *threshold : { "", "x", "1.5", "-0.1", "0.3.1" })
        {
            f.Smooth = true;
            f.Threshold = threshold;
            BOOST_CHECK_MESSAGE(FieldsWrong(pfSmooth, f) != "", "threshold [" << threshold << "]");
            f.Smooth = false;                                           // the field is gray then
            BOOST_CHECK_EQUAL(FieldsWrong(pfSmooth, f), "");
        }
        f = good;
        f.Part = true;
        f.Left = "0.8";
        f.Right = "0.2";
        BOOST_CHECK(FieldsWrong(pfPart, f) != "");
        f.Right = "900";                                                // wider than the picture
        BOOST_CHECK(FieldsWrong(pfPart, f) != "");
        f.Left = "100";
        f.Right = "800";
        BOOST_CHECK_EQUAL(FieldsWrong(pfPart, f), "");
        f.Top = "";
        BOOST_CHECK(FieldsWrong(pfPart, f) != "");
        f = good;
        f.Pictures = "0";
        BOOST_CHECK(FieldsWrong(pfPictures, f) != "");
        f = good;
        f.LastClock = "one";
        BOOST_CHECK(FieldsWrong(pfClock, f) != "");
        f = good;
        f.Some = true;
        f.SomeFrom = "10";
        f.SomeTo = "5";
        BOOST_CHECK(FieldsWrong(pfSome, f) != "");
        f.SomeTo = "31";                                                // there are only 30
        BOOST_CHECK(FieldsWrong(pfSome, f) != "");
        f.SomeTo = "30";
        BOOST_CHECK_EQUAL(FieldsWrong(pfSome, f), "");
        f = good;
        f.FileName = "a\\b.png";
        BOOST_CHECK(FieldsWrong(pfFileName, f) != "");
        for (const char *name : { "a\"b.png", "what?.png", "a*.png", "a|b", "<a>" })
        {
            f.FileName = name;
            BOOST_CHECK_MESSAGE(FieldsWrong(pfFileName, f) != "", "name [" << name << "]");
        }
        f.FileName = "a b (1).png";
        BOOST_CHECK_EQUAL(FieldsWrong(pfFileName, f), "");
        f.Folder = "C:\\what?\\";
        BOOST_CHECK(FieldsWrong(pfFileName, f) != "");
    }

    //--------------------------------------------------------------------------
    // Whoever chooses a size from the list gets it, whatever the line said before.
    BOOST_AUTO_TEST_CASE( AChoiceFromTheList )
    {
        const TestFile ini("quickres.ini", "[800x600, No AA]\nWidth=800\nHeight=600\nAntialias=Off\n[fine]\nQuality=11\n");
        OptionLine line("-J +W1200 +R4 +H900 +A0.1 +KFF30");
        BOOST_CHECK_EQUAL(ChoiceOverLine(ini.Name() + "[fine]", line), "");
        BOOST_CHECK_EQUAL(line.Text(), "-J +W1200 +R4 +H900 +A0.1 +KFF30");
        BOOST_CHECK_EQUAL(ChoiceOverLine(ini.Name() + "[800x600, No AA]", line), "+W1200 +H900 +A0.1");
        BOOST_CHECK_EQUAL(line.Text(), "-J +R4 +KFF30");
        BOOST_CHECK_EQUAL(ChoiceOverLine(ini.Name() + "[800x600, No AA]", line), "");
        BOOST_CHECK_EQUAL(ChoiceOverLine("nowhere.ini[x]", line), "");
        BOOST_CHECK_EQUAL(line.Text(), "-J +R4 +KFF30");
    }

BOOST_AUTO_TEST_SUITE_END()
