//******************************************************************************
///
/// @file tests/windows/test_sizes.cpp
///
/// Tests of windows/pvsizes.cpp: which entries the menu Size and Quality has for the
/// sections of the file with the sizes (quickres.ini), and which of them belong together.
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

#include "pvsizes.h"

#include <string>
#include <vector>

#include "check.h"

using namespace povwin ;

namespace
{

// what the sections set: "[a] 800x600; [b] 800x600 smooth; [c] 0x0 other"
std::string Read (const std::string& Ini)
{
  std::string all ;

  for (const SizeSection& s : ReadSizes (Ini))
    all += (all.empty () ? "" : "; ") + s.Name + " " + std::to_string (s.Width) + "x" + std::to_string (s.Height) +
           (s.Smooth ? " smooth" : "") + (s.Other ? " other" : "") ;
  return (all) ;
}

// what one section of this content sets
std::string One (const std::string& Content)
{
  return (Read ("[a]\n" + Content).substr (4)) ;
}

// the entries of the menu, each with its sections: "800 x 600 = [b] | [a]", without smooth edges and with them
std::string Entries (const std::vector<SizeSection>& Sections, const std::vector<SizeEntry>& Menu)
{
  std::string all ;

  for (const SizeEntry& e : Menu)
    all += (all.empty () ? "" : "; ") + e.Text + " = " + (e.Plain >= 0 ? Sections [e.Plain].Name : "-") + " | " + (e.Smooth >= 0 ? Sections [e.Smooth].Name : "-") ;
  return (all) ;
}

std::string Entries (const std::string& Ini)
{
  const std::vector<SizeSection> sections = ReadSizes (Ini) ;

  return (Entries (sections, SizeEntries (sections))) ;
}

std::string Section (const std::string& Name, int Width, int Height, const std::string& More)
{
  return ("[" + Name + "]\nWidth=" + std::to_string (Width) + "\nHeight=" + std::to_string (Height) + "\n" + More + "\n\n") ;
}

}

TEST_GROUP (SizesRead)
{
  CHECK_EQ (Read ("[800x600, No AA]\nWidth=800\nHeight=600\nAntialias=Off\n\n[800x600, AA 0.3]\nWidth=800\nHeight=600\nAntialias=On\nAntialias_Threshold=0.3\n"),
            std::string ("[800x600, No AA] 800x600; [800x600, AA 0.3] 800x600 smooth")) ;
  CHECK_EQ (Read (""), std::string ("")) ;
  CHECK_EQ (Read ("\r\n  \r\n; nothing\r\n"), std::string ("")) ;

  // other spellings of the same
  CHECK_EQ (One ("width = 640\r\nHEIGHT\t=\t480\r\nantialias = yes\r\n"), std::string ("640x480 smooth")) ;
  CHECK_EQ (One ("Width=640 ; the width\nHeight=480 # the height\nAntialias=true"), std::string ("640x480 smooth")) ;
  CHECK_EQ (One ("Width=\"640\"\nHeight='480'\nAntialias=1"), std::string ("640x480 smooth")) ;
  CHECK_EQ (One ("+W640 +H480 +A0.3"), std::string ("640x480 smooth")) ;
  CHECK_EQ (One ("+w640\n+h480\n+a\n"), std::string ("640x480 smooth")) ;
  CHECK_EQ (One ("/W640 -H480 -A"), std::string ("640x480")) ;
  CHECK_EQ (One ("+W\"640\" +H'480' +A +AM2 +R4 -J +AC0.9 +AG2.2"), std::string ("640x480 smooth")) ;
  CHECK_EQ (One ("Width=640\nHeight=480\nAntialias=On\nSampling_Method=2\nAntialias_Depth=4\nJitter=Off\nJitter_Amount=0.5\nAntialias_Gamma=2.5\nAntialias_Confidence=0.9"),
            std::string ("640x480 smooth")) ;
  CHECK_EQ (One ("Width=640\nHeight=480\nAntialias=No"), std::string ("640x480")) ;
  CHECK_EQ (One ("Width=640\nHeight=480\nAntialias=0"), std::string ("640x480")) ;
  // the last one counts
  CHECK_EQ (One ("Width=640\nHeight=480\n+W800 +H600\nAntialias=On\n-A"), std::string ("800x600")) ;
  // a section may begin in the middle of nothing, and have its first option on the same line
  CHECK_EQ (Read ("  [ a ]  Width=640\nHeight=480\n"), std::string ("[ a ] 640x480")) ;

  // no size, or half of one
  CHECK_EQ (One ("Antialias=On"), std::string ("0x0 smooth")) ;
  CHECK_EQ (One ("Width=640"), std::string ("640x0")) ;
  CHECK_EQ (One (""), std::string ("0x0")) ;

  // something else
  CHECK_EQ (One ("Width=640\nHeight=480\nQuality=4"), std::string ("640x480 other")) ;
  CHECK_EQ (One ("+W640 +H480 +SP16"), std::string ("640x480 other")) ;
  CHECK_EQ (One ("+W640 +H480 +HIextra.inc"), std::string ("640x480 other")) ;
  CHECK_EQ (One ("+W640 +H480 +RP2"), std::string ("640x480 other")) ;
  CHECK_EQ (One ("Width=640\nHeight=480\nmore.ini"), std::string ("640x480 other")) ;
  CHECK_EQ (One ("Width=640\nHeight=480\n\"my file.ini\""), std::string ("640x480 other")) ;
  CHECK_EQ (One ("Width=640\nHeight=480\n;Quality=4\n#+Q4"), std::string ("640x480")) ;

  // what stands before the first section holds for all of them, so it makes none of them special
  CHECK_EQ (Read ("Width=640\nHeight=480\nQuality=9\n[No AA]\nAntialias=Off\n[AA]\nAntialias=On\n[large]\nWidth=1280\nHeight=960\n"),
            std::string ("[No AA] 640x480; [AA] 640x480 smooth; [large] 1280x960")) ;
  // two sections with one name count as one, as they do for a render
  CHECK_EQ (Read ("[a]\nWidth=640\n[b]\nWidth=1\nHeight=1\n[A]\nHeight=480\n"), std::string ("[a] 640x480; [b] 1x1")) ;
  // a name without an end is none
  CHECK_EQ (Read ("[a\nWidth=640\n[b]\nWidth=1\nHeight=1\n"), std::string ("[b] 1x1")) ;
}

TEST_GROUP (SizesEntries)
{
  CHECK_EQ (Entries (""), std::string ("")) ;
  // each size once, the smallest first, whatever the order in the file and whatever the sections are called
  CHECK_EQ (Entries (Section ("wide", 1920, 1080, "Antialias=On") + Section ("800x600, AA 0.3", 800, 600, "Antialias=On\nAntialias_Threshold=0.3") +
                     Section ("800x600, No AA", 800, 600, "Antialias=Off") + Section ("small", 160, 120, "")),
            std::string ("160 x 120 = [small] | -; 800 x 600 = [800x600, No AA] | [800x600, AA 0.3]; 1920 x 1080 = - | [wide]")) ;
  // as many pixels: the narrower first
  CHECK_EQ (Entries (Section ("a", 400, 200, "") + Section ("b", 200, 400, "")), std::string ("200 x 400 = [b] | -; 400 x 200 = [a] | -")) ;

  // below them, with their own names and in the order of the file: what sets something else, and what gives no size
  CHECK_EQ (Entries (Section ("640x480, quick", 640, 480, "Quality=4") + "[Nice]\nAntialias=On\n\n" + Section ("640x480", 640, 480, "") + Section ("R&D", 100, 100, "+SP8")),
            std::string ("640 x 480 = [640x480] | -; 640x480, quick = [640x480, quick] | -; Nice = - | [Nice]; R&&D = [R&D] | -")) ;

  // a third section for a size: with other values it has its own entry, with the same ones it is no other choice
  CHECK_EQ (Entries (Section ("a", 640, 480, "") + Section ("b", 640, 480, "+A0.3") + Section ("c", 640, 480, "+A0.05 +AM2") + Section ("d", 640, 480, "Antialias=On\nAntialias_Threshold=.30")),
            std::string ("640 x 480 = [a] | [b]; c = - | [c]")) ;
  // without smooth edges their values say nothing
  CHECK_EQ (Entries (Section ("a", 640, 480, "") + Section ("b", 640, 480, "-A0.3")), std::string ("640 x 480 = [a] | -")) ;
}

TEST_GROUP (SizesChosen)
{
  const std::vector<SizeSection> sections = ReadSizes (
    Section ("a", 640, 480, "") + Section ("b", 640, 480, "+A0.3") + Section ("c", 320, 240, "+A0.3") + Section ("d", 640, 480, "+A0.30") + Section ("e", 320, 240, "Quality=1")) ;
  const std::vector<SizeEntry> menu = SizeEntries (sections) ;

  CHECK_EQ (Entries (sections, menu), std::string ("320 x 240 = - | [c]; 640 x 480 = [a] | [b]; e = [e] | -")) ;
  CHECK_EQ (EntryOfSection (menu, sections, 0), 1) ;
  CHECK_EQ (EntryOfSection (menu, sections, 1), 1) ;
  CHECK_EQ (EntryOfSection (menu, sections, 2), 0) ;
  CHECK_EQ (EntryOfSection (menu, sections, 3), 1) ;        // the same as b, so it has the same entry
  CHECK_EQ (EntryOfSection (menu, sections, 4), 2) ;
  CHECK_EQ (EntryOfSection (menu, sections, -1), -1) ;
  CHECK_EQ (EntryOfSection (std::vector<SizeEntry> (), sections, 0), -1) ;

  // smooth edges stay as they are when another size is chosen, if that size has both
  CHECK_EQ (SectionOfEntry (menu [1], false), 0) ;
  CHECK_EQ (SectionOfEntry (menu [1], true), 1) ;
  CHECK_EQ (SectionOfEntry (menu [0], false), 2) ;
  CHECK_EQ (SectionOfEntry (menu [0], true), 2) ;
  CHECK_EQ (SectionOfEntry (menu [2], true), 4) ;
}

// a menu has room for twenty of them, and the chosen one is always there
TEST_GROUP (SizesManySections)
{
  std::string ini ;

  for (int i = 200 ; i > 0 ; i--)
    ini += Section ("size " + std::to_string (i), 10 * i, 10, i % 2 != 0 ? "" : "Quality=5") ;
  const std::vector<SizeSection> sections = ReadSizes (ini) ;
  const std::vector<SizeEntry> all = SizeEntries (sections) ;
  CHECK_EQ ((int) sections.size (), 200) ;
  CHECK_EQ ((int) all.size (), 200) ;
  CHECK_EQ (all [0].Text, std::string ("10 x 10")) ;
  CHECK_EQ (all [99].Text, std::string ("1990 x 10")) ;
  CHECK_EQ (all [100].Text, std::string ("size 200")) ;

  std::vector<SizeEntry> menu = all ;
  LimitEntries (menu, 20, -1) ;
  CHECK_EQ ((int) menu.size (), 20) ;
  CHECK_EQ (menu [19].Text, std::string ("390 x 10")) ;
  menu = all ;
  LimitEntries (menu, 20, 5) ;
  CHECK_EQ (menu [19].Text, std::string ("390 x 10")) ;
  menu = all ;
  LimitEntries (menu, 20, 150) ;
  CHECK_EQ ((int) menu.size (), 20) ;
  CHECK_EQ (menu [18].Text, std::string ("370 x 10")) ;
  CHECK_EQ (menu [19].Text, all [150].Text) ;
  menu.resize (3) ;
  LimitEntries (menu, 20, 2) ;
  CHECK_EQ ((int) menu.size (), 3) ;
}

// the file that comes with POV-Ray: a section of every kind, and all of them in the menu
TEST_GROUP (SizesShipped)
{
  std::string ini ;
  std::string source = __FILE__ ;               // tests\windows\test_sizes.cpp in the folder of the source
  for (int i = 0 ; i < 3 ; i++)
    source.erase (source.find_last_of ("\\/")) ;
  FILE        *file = fopen ((source + "\\distribution\\ini\\quickres.ini").c_str (), "rb") ;

  if (!CHECK (file != NULL))
    return ;
  for (int c ; (c = fgetc (file)) != EOF ; )
    ini += (char) c ;
  fclose (file) ;

  const std::vector<SizeSection> sections = ReadSizes (ini) ;
  const std::vector<SizeEntry> menu = SizeEntries (sections) ;
  CHECK (sections.size () > 20) ;
  CHECK (menu.size () > 10 && menu.size () <= 20) ;
  for (size_t i = 0 ; i < sections.size () ; i++)
  {
    CHECK_CONTEXT ("%s", sections [i].Name.c_str ()) ;
    CHECK (EntryOfSection (menu, sections, (int) i) >= 0) ;
    CHECK (sections [i].Width > 0 && sections [i].Height > 0) ;
  }
  int         pairs = 0 ;
  for (const SizeEntry& e : menu)
    pairs += e.Plain >= 0 && e.Smooth >= 0 ;
  CHECK (pairs >= 12) ;
}
