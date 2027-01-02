//******************************************************************************
///
/// @file windows/pvhelppages.cpp
///
/// Which page of the wiki explains a word, and the address that asks for it: the help of a program that has no help file.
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

#include "pvhelppages.h"

#include <ctype.h>
#include <string.h>

#include <algorithm>

namespace povwin
{

namespace
{

// (the one place where the address stands)
const char      Site [] = "https://www.povray.org/documentation/help/" ;
const char      ContentsPage [] = "Documentation:Contents" ;

// The words by which the program asks for help about its own parts: they are what the index of the help file calls them.
const struct
{
  const char    *Word ;
  const char    *Page ;
}
OwnWords [] =
{
  { "Adding New Resolutions",       "Documentation:Windows_Section_3#Adding_New_Resolutions" },
  { "alternate render file",        "Documentation:Windows_Section_2#Using_the_Internal_Editor" },
  { "associations",                 "Documentation:Windows_Section_2#File_Associations" },
  { "auto-reload",                  "Documentation:Windows_Section_5.1#Auto-Reload_sub-menu" },
  { "Bug Reports",                  "Documentation:Windows_Section_6#Bug_Reports" },
  { "command-line dialog",          "Documentation:Windows_Section_5.2#Edit_Settings/Render_dialog" },
  { "command-line options",         "Reference:Command-Line_and_INI-File_Options" },
  { "Contributors to POV-Ray",      "Documentation:Tutorial_Section_5#Contributors_to_POV-Ray" },
  { "drag and drop",                "Documentation:Windows_Section_2#Dragging_and_Dropping_Files" },
  { "Edit Menu",                    "Documentation:Windows_Section_5#Edit_Menu" },
  { "Editor Menu",                  "Documentation:Windows_Section_5.1#Editor_Menu" },
  { "File Menu",                    "Documentation:Windows_Section_5#File_Menu" },
  { "File Queue",                   "Documentation:Windows_Section_5.2#File_Queue_dialog" },
  { "Insert Menu",                  "Documentation:Windows_Section_5.2#Insert_Menu" },
  { "Keep Single Instance",         "Documentation:Windows_Section_5.2#Keep_Single_Instance" },
  { "Options Menu",                 "Documentation:Windows_Section_5.2#Options_Menu" },
  { "Preset Rendering Options",     "Documentation:Windows_Section_4#Preset_Rendering_Options" },
  { "Render Menu",                  "Documentation:Windows_Section_5.2#Render_Menu" },
  { "Render Window",                "Documentation:Windows_Section_4#The_Render_Window" },
  { "Render Window Menu",           "Documentation:Windows_Section_5.3#The_Render_Window_context_menu" },
  { "Run Benchmark",                "Documentation:Windows_Section_5.2#Run_Benchmark" },
  { "Scene Description Language",   "Documentation:Reference_Table_of_Contents" },
  { "Search Menu",                  "Documentation:Windows_Section_5#Search_Menu" },
  { "sounds",                       "Documentation:Windows_Section_5.2#Sound_Settings_dialog" },
  { "Support Library Licenses",     "Documentation:Tutorial_Section_5#Support_Library_Licenses" },
  { "Toolbar Command Line",         "Documentation:Windows_Section_4#Toolbar_Command_Line" },
  { "Tools Menu",                   "Documentation:Windows_Section_5.3#Tools_Menu" },
  { "welcome",                      "Documentation:Windows_Table_of_Contents" },
  { "Window Menu",                  "Documentation:Windows_Section_5.3#Window_Menu" },
} ;

// The page of a place, for one of its words. Where the wiki marks a word for its index the mark begins with small letters, and goes on
// as it was written.
std::string PageFor (const HelpPlace &Place, std::string Word)
{
  static const char mark [] = "#Index_Entry_" ;
  std::string       page = Place.Page ;
  const size_t      star = page.find ('*') ;

  if (star == std::string::npos)
    return (page) ;
  if (star >= sizeof (mark) - 1 && page.compare (star - (sizeof (mark) - 1), sizeof (mark) - 1, mark) == 0)
    for (char &c : Word)
      c = (char) tolower ((unsigned char) c) ;
  return (page.replace (star, 1, Word)) ;
}

// The subject of a word that the table has, with the page and the place on it apart.
HelpSubject Subject (const std::string &Topic, const std::string &Page)
{
  const size_t          hash = Page.find ('#') ;
  HelpSubject           found ;

  found.Topic = Topic ;
  found.Page = Page.substr (0, hash) ;
  if (hash != std::string::npos)
    found.Place = Page.substr (hash + 1) ;
  return (found) ;
}

// without a page if there is none
HelpSubject SubjectOf (std::string Word)
{
  HelpSubject   found ;

  Word.erase (0, Word.find_first_not_of (' ')) ;
  Word.erase (Word.find_last_not_of (' ') + 1) ;
  for (const auto &own : OwnWords)
    if (_stricmp (own.Word, Word.c_str ()) == 0)
      return (Subject (own.Word, own.Page)) ;

  if (!Word.empty () && Word [0] == '#')
    Word.erase (0, 1) ;
  if (Word.empty ())
    return (found) ;
  for (size_t i = 0 ; i < HelpPlaceCount ; i++)
  {
    for (const char *at = HelpPlaces [i].Words ; *at != '\0' ; at += strspn (at, " "))
    {
      const std::string word (at, strcspn (at, " ")) ;

      if (word == Word)
        return (Subject (word, PageFor (HelpPlaces [i], word))) ;
      if (found.Page.empty () && _stricmp (word.c_str (), Word.c_str ()) == 0)
        found = Subject (word, PageFor (HelpPlaces [i], word)) ;                // (unless there is one that is spelled like this)
      at += word.size () ;
    }
  }
  return (found) ;
}

// A text as it can stand in an address: every sign is written with its number, but for the plain ones and those in Stay.
std::string Written (const std::string &Text, const char *Stay = "")
{
  static const char     plain [] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-._~" ;
  static const char     digits [] = "0123456789ABCDEF" ;
  std::string           written ;

  for (const char c : Text)
  {
    if (c != '\0' && (strchr (plain, c) != NULL || strchr (Stay, c) != NULL))
      written += c ;
    else
    {
      written += '%' ;
      written += digits [(unsigned char) c >> 4] ;
      written += digits [(unsigned char) c & 15] ;
    }
  }
  return (written) ;
}

// one more value of an address, unless it is empty
void AddValue (std::string *Address, const char *Name, const std::string &Value)
{
  if (!Value.empty ())
    *Address += (Address->find ('?') == std::string::npos ? "?" : "&") + std::string (Name) + "=" + Value ;
}

bool BeginsWith (const std::string &Text, const char *Begin)
{
  return (_strnicmp (Text.c_str (), Begin, strlen (Begin)) == 0) ;
}

// Whether this is the full path, with its drive, of a file that is a page by its name. The path gets the slashes of an address.
bool IsPage (std::string *Path)
{
  const std::string     end = Path->substr (std::min (Path->rfind ('.'), Path->size ())) ;

  std::replace (Path->begin (), Path->end (), '\\', '/') ;
  return (isalpha ((unsigned char) Path->c_str () [0]) && Path->compare (1, 2, ":/") == 0 &&
          (_stricmp (end.c_str (), ".html") == 0 || _stricmp (end.c_str (), ".htm") == 0)) ;
}

}
// end of the anonymous namespace

HelpSubject FindHelp (const std::string &Words)
{
  for (size_t at = 0, end ; at <= Words.size () ; at = end + 1)
  {
    end = Words.find (';', at) ;
    if (end == std::string::npos)
      end = Words.size () ;
    const HelpSubject found = SubjectOf (Words.substr (at, end - at)) ;
    if (!found.Page.empty ())
      return (found) ;
  }
  return (Subject ("", ContentsPage)) ;
}

std::string HelpAddress (const std::string &Words, const HelpAsker &Asker)
{
  const HelpSubject     found = FindHelp (Words) ;
  const std::string     section = found.Place.substr (0, found.Place.find (":~:")) ;         // (without what only tells the browser to look for the word)
  std::string           address = Asker.Site.empty () ? Site : Asker.Site ;

  AddValue (&address, "topic", Written (found.Topic)) ;
  AddValue (&address, "page", found.Page) ;                                                 // (the table has both of them as an address needs them)
  AddValue (&address, "section", section) ;
  AddValue (&address, "version", Written (Asker.Version)) ;
  AddValue (&address, "build", Written (Asker.Build)) ;
  AddValue (&address, "previous", Written (Asker.Before)) ;
  // The place once more, for the browser: a server doesn't get to see this part, and if it only sends the browser on to the page, the browser
  // takes it along.
  if (!found.Place.empty ())
    address += "#" + found.Place ;
  return (address) ;
}

std::string HelpSite (const std::string &Setting)
{
  static const char     signs [] = "/:?&=%+,;@!$'()*[]" ;                                   // what has a meaning in an address, but for the #
  static const char     file [] = "file:///" ;
  std::string           page = Setting ;

  // by its path: what has a meaning in an address is only a sign of a name here
  if (IsPage (&page))
    return (file + Written (page, "/:")) ;

  // (what comes behind a # is the place on the page, and only the help knows that; a zero would end the name of a file)
  if (Setting.find ('#') != std::string::npos || Setting.find ("%00") != std::string::npos)
    return ("") ;
  if (BeginsWith (Setting, file))
  {
    const std::string   rest = Setting.substr (strlen (file)) ;

    page = rest.substr (0, rest.find ('?')) ;
    return (IsPage (&page) ? file + Written (page + rest.substr (page.size ()), signs) : "") ;
  }
  for (const char *web : { "http://", "https://" })
    if (BeginsWith (Setting, web) && strcspn (Setting.c_str () + strlen (web), "/?") > 0)   // (a site has a name)
      return (web + Written (Setting.substr (strlen (web)), signs)) ;
  return ("") ;
}

std::wstring BrowserCommand (const std::wstring &Template, const std::string &Address)
{
  const std::wstring    address (Address.begin (), Address.end ()) ;                        // (all of its signs are ASCII)
  const size_t          at = Template.find (L"%1") ;

  if (at == std::wstring::npos)
    return (Template + L" \"" + address + L"\"") ;
  return (Template.substr (0, at) + address + Template.substr (at + 2)) ;
}

// Made from the wiki's page "Reference: Keywords", which says where each keyword and option is explained, and from the marks for the index in
// the other pages of the reference, by which the macros and functions of the include files are found. About a hundred of those are described
// without a mark: with ":~:text=" in the address the browser looks for the word itself, and one that does not know this opens the page at its
// top. If a page of the wiki gets another name, or a part of one, it changes here too.
const HelpPlace         HelpPlaces [] =
{
// the table begins here
  { "Documentation:Windows_Section_1#Clockless_Animation", "Clockless_Animation" },
  { "Documentation:Windows_Section_1#Real-Time_Raytracing",
    "Real_Time_Raytracing Real_Time_Raytracing_Frame_Rate Real_Time_Raytracing_Render_Ahead" },
  { "Reference:Agate_Pattern", "agate agate_turb" },
  { "Reference:Animation_Options#Cyclic_Animation", "cyclic_animation" },
  { "Reference:Animation_Options#Index_Entry_*", "Field_Render Odd_Field" },
  { "Reference:Animation_Options#Index_Entry_*_ini-option", "Clock Final_Clock Final_Frame Initial_Clock Initial_Frame" },
  { "Reference:Animation_Options#Subsets_of_Animation_Frames", "frame_step subset_end_frame subset_start_frame" },
  { "Reference:Aoi_Pattern", "aoi" },
  { "Reference:Array", "array dictionary global mixed" },
  { "Reference:Arrays.inc#Index_Entry_include_files_*",
    "ARRAYS_WriteDF3 Rand_Array_Item Resize_Array Reverse_Array Sort_Array Sort_Compare Sort_Partial_Array Sort_Swap_Data" },
  { "Reference:Average_Pattern", "average" },
  { "Reference:Background", "background" },
  { "Reference:Bicubic_Patch", "bicubic_patch flatness type u_steps v_steps" },
  { "Reference:Bicubic_Patch#Index_Entry_*", "bezier" },
  { "Reference:Bitmap_Modifiers#The_interpolate_Option", "interpolate" },
  { "Reference:Bitmap_Modifiers#The_map_type_Option", "map_type" },
  { "Reference:Bitmap_Modifiers#The_once_Option", "once" },
  { "Reference:Blob", "blob component hierarchy strength threshold" },
  { "Reference:Bounded_By_Object_Modifier", "bounded_by" },
  { "Reference:Box", "box" },
  { "Reference:Boxed_Pattern", "boxed" },
  { "Reference:Bozo_Pattern", "bozo" },
  { "Reference:Brick_Pattern", "brick brick_size" },
  { "Reference:Bump_Map", "bump_map" },
  { "Reference:Bump_Map#Bump_Size", "bump_size" },
  { "Reference:Bump_Map#Use_Index_and_Use_Color", "use_color use_colour use_index" },
  { "Reference:Bumps_Pattern", "bumps" },
  { "Reference:Camera", "camera" },
  { "Reference:Camera#Fisheye_projection", "fisheye" },
  { "Reference:Camera#Focal_Blur", "aperture blur_samples bokeh confidence focal_point variance" },
  { "Reference:Camera#Index_Entry_*", "mesh_camera" },
  { "Reference:Camera#Location_and_Look_At", "location look_at" },
  { "Reference:Camera#Omnimax_projection", "omnimax" },
  { "Reference:Camera#Orthographic_projection", "orthographic" },
  { "Reference:Camera#Panoramic_projection", "panoramic" },
  { "Reference:Camera#Perspective_projection", "perspective" },
  { "Reference:Camera#Placing_the_Camera", "angle" },
  { "Reference:Camera#The_Direction_Vector", "direction" },
  { "Reference:Camera#The_Sky_Vector", "sky" },
  { "Reference:Camera#Ultra_wide_angle_projection", "ultra_wide_angle" },
  { "Reference:Camera#Up_and_Right_Vectors", "right up" },
  { "Reference:Camera#User_defined_projection", "user_defined" },
  { "Reference:Cells_Pattern", "cells" },
  { "Reference:Checker_Pattern", "checker" },
  { "Reference:Clipped_By_Object_Modifier", "clipped_by" },
  { "Reference:Color_Expressions", "color colour" },
  { "Reference:Color_Expressions#Color_Keywords", "blue filter green red transmit" },
  { "Reference:Color_Expressions#Color_Operators", "gray grey" },
  { "Reference:Color_Expressions#Color_Vectors", "rgb rgbf rgbft rgbt" },
  { "Reference:Color_Expressions#sRGB_Colors", "srgb srgbf srgbft srgbt" },
  { "Reference:Color_Map", "blend_gamma blend_mode color_map colour_map" },
  { "Reference:Color_Map#Index_Entry_*", "blend_map" },
  { "Reference:Colors.inc#Index_Entry_include_files_*",
    "CHSL2RGB CHSV2RGB CLab2RGB CLab2RGB_D65 CRGB2HSL CRGB2HSV CRGB2Lab CRGB2Lab_D65 CRGB2XYZ CXYZ2RGB" },
  { "Reference:Comments#Index_Entry_*", "comment" },
  { "Reference:Conditional_Directives#The_for_Directive", "for" },
  { "Reference:Conditional_Directives#The_if...else...end_Directives", "else elseif end if" },
  { "Reference:Conditional_Directives#The_ifdef_and_ifndef_Directives", "ifdef ifndef" },
  { "Reference:Conditional_Directives#The_switch.2C_case.2C_range_and_break_Directives", "break case range switch" },
  { "Reference:Conditional_Directives#The_while...end_Directive", "while" },
  { "Reference:Cone", "cone" },
  { "Reference:Constructive_Solid_Geometry#Index_Entry_*", "CSG" },
  { "Reference:Crackle_Pattern", "crackle form metric solid" },
  { "Reference:Cubic", "cubic" },
  { "Reference:Cutaway_Textures", "cutaway_textures" },
  { "Reference:Cylinder", "cylinder" },
  { "Reference:Cylindrical_Pattern", "cylindrical" },
  { "Reference:Debug.inc#:~:text=*", "Debug_Inc_Stack Debug_Message Set_Debug" },
  { "Reference:Declare_and_Local_Directives#Declaring_identifiers", "declare" },
  { "Reference:Declare_and_Local_Directives#Deprecation_Support", "deprecated" },
  { "Reference:Declare_and_Local_Directives#Destroying_Identifiers_with_undef", "undef" },
  { "Reference:Declare_and_Local_Directives#declare_vs._local", "local" },
  { "Reference:Default_Directive", "default" },
  { "Reference:Density", "density" },
  { "Reference:Density#Density_Maps_and_Density_Lists", "density_map" },
  { "Reference:Density_File_Pattern", "density_file df3" },
  { "Reference:Dents_Pattern", "dents" },
  { "Reference:Difference", "difference" },
  { "Reference:Disc", "disc" },
  { "Reference:Display_Output_Options", "display display_gamma" },
  { "Reference:Display_Output_Options#Display_Related_Settings", "pause_when_done verbose" },
  { "Reference:Display_Output_Options#Index_Entry_*_ini-option", "Draw_Vistas Palette Video_Mode" },
  { "Reference:Display_Output_Options#Mosaic_Preview", "preview_end_size preview_start_size" },
  { "Reference:Display_Output_Options#Shared_Display_Buffer", "shared_memory_file" },
  { "Reference:Double_Illuminate_Object_Modifier", "double_illuminate" },
  { "Reference:Facets_Pattern", "coords facets size" },
  { "Reference:File_I/O_Directives", "fclose read" },
  { "Reference:File_I/O_Directives#Index_Entry_*", "sint16be sint16le sint32be sint32le sint8 uint16be uint16le uint8 write" },
  { "Reference:File_I/O_Directives#The_fopen_Directive", "append fopen" },
  { "Reference:File_Output_Options", "output_to_file" },
  { "Reference:File_Output_Options#Index_Entry_*", "Buffer_Output Buffer_Size" },
  { "Reference:File_Output_Options#Index_Entry_*_ini-option", "Greyscale_Output" },
  { "Reference:File_Output_Options#Index_Entry_output_*", "BMP OpenEXR" },
  { "Reference:File_Output_Options#Output_File_Dithering", "dither dither_method" },
  { "Reference:File_Output_Options#Output_File_Gamma", "file_gamma" },
  { "Reference:File_Output_Options#Output_File_Name", "output_file_name" },
  { "Reference:File_Output_Options#Output_File_Type",
    "bits_per_color Bits_Per_Colour compression grayscale_output output_alpha output_file_type" },
  { "Reference:Finish", "finish" },
  { "Reference:Finish#Ambient", "ambient" },
  { "Reference:Finish#Brilliance", "brilliance" },
  { "Reference:Finish#Conserve_Energy_for_Reflection", "conserve_energy" },
  { "Reference:Finish#Crand_Graininess", "crand" },
  { "Reference:Finish#Diffuse", "albedo" },
  { "Reference:Finish#Diffuse_Reflection_Items", "diffuse" },
  { "Reference:Finish#Emission", "emission" },
  { "Reference:Finish#Index_Entry_*", "SSLT" },
  { "Reference:Finish#Iridescence", "irid thickness" },
  { "Reference:Finish#Metallic_Highlight_Modifier", "metallic" },
  { "Reference:Finish#Phong_Highlights", "phong phong_size" },
  { "Reference:Finish#Specular_Highlight", "roughness specular" },
  { "Reference:Finish#Specular_Reflection", "exponent fresnel reflection reflection_exponent" },
  { "Reference:Finish#Subsurface_Light_Transport", "mm_per_unit subsurface translucency" },
  { "Reference:Fog", "distance fog fog_alt fog_offset fog_type turb_depth" },
  { "Reference:Fractal_Pattern", "exterior julia magnet mandel" },
  { "Reference:Function#Index_Entry_*", "Functions" },
  { "Reference:Function#Sum_and_Product_functions", "prod sum" },
  { "Reference:Functions.inc#Index_Entry_include_files_*",
    "eval_pigment f_algbr_cyl1 f_algbr_cyl2 f_algbr_cyl3 f_algbr_cyl4 f_bicorn f_bifolia f_blob f_blob2 f_boy_surface f_comma"
    " f_cross_ellipsoids f_crossed_trough f_cubic_saddle f_cushion f_devils_curve f_devils_curve_2d f_dupin_cyclid f_ellipsoid f_enneper"
    " f_flange_cover f_folium_surface f_folium_surface_2d f_glob f_heart f_helical_torus f_helix1 f_helix2 f_hetero_mf f_hex_x f_hex_y"
    " f_hunt_surface f_hyperbolic_torus f_isect_ellipsoids f_kampyle_of_eudoxus f_kampyle_of_eudoxus_2d f_klein_bottle f_kummer_surface_v1"
    " f_kummer_surface_v2 f_lemniscate_of_gerono f_lemniscate_of_gerono_2d f_mesh1 f_mitre f_nodal_cubic f_noise3d f_noise_generator f_odd"
    " f_ovals_of_cassini f_parabolic_torus f_paraboloid f_ph f_pillow f_piriform f_piriform_2d f_poly4 f_polytubes f_quantum"
    " f_quartic_cylinder f_quartic_paraboloid f_quartic_saddle f_r f_ridge f_ridged_mf f_rounded_box f_scallop_wave f_sine_wave f_snoise3d"
    " f_sphere f_spikes f_spikes_2d f_spiral f_steiners_roman f_strophoid f_strophoid_2d f_superellipsoid f_th f_torus f_torus2"
    " f_torus_gumdrop f_umbrella f_witch_of_agnesi f_witch_of_agnesi_2d" },
  { "Reference:Functions.inc#Internal_Functions", "internal" },
  { "Reference:Functions.inc#Pattern_functions:~:text=*",
    "f_agate f_boxed f_bozo f_brick f_bumps f_checker f_crackle f_cylindrical f_dents f_gradientX f_gradientY f_gradientZ f_granite"
    " f_hexagon f_leopard f_mandel f_marble f_onion f_planar f_radial f_ripples f_spherical f_spiral1 f_spiral2 f_spotted f_waves f_wood"
    " f_wrinkles" },
  { "Reference:General_Output_Options#Index_Entry_*", "Resolution" },
  { "Reference:General_Output_Options#Index_Entry_*_ini-option", "Height Test_Abort Test_Abort_Count Width" },
  { "Reference:General_Output_Options#Max_Image_Buffer_Memory", "max_image_buffer_memory" },
  { "Reference:General_Output_Options#Partial_Output_Options", "end_column end_row start_column start_row" },
  { "Reference:General_Output_Options#Resuming_Options", "continue_trace create_continue_trace_log create_ini" },
  { "Reference:Glass.inc#Glass_interior_macros:~:text=*", "I_Glass_Exp I_Glass_Sqr" },
  { "Reference:Global_Settings", "global_settings" },
  { "Reference:Global_Settings#ADC_Bailout", "adc_bailout" },
  { "Reference:Global_Settings#Ambient_Light", "ambient_light" },
  { "Reference:Global_Settings#Assumed_Gamma", "assumed_gamma" },
  { "Reference:Global_Settings#Charset", "ascii charset utf8" },
  { "Reference:Global_Settings#HF_Gray_16", "hf_gray_16 hf_grey_16" },
  { "Reference:Global_Settings#Irid_Wavelength", "irid_wavelength" },
  { "Reference:Global_Settings#Max_Intersections", "max_intersections" },
  { "Reference:Global_Settings#Max_Trace_Level", "max_trace_level" },
  { "Reference:Global_Settings#Number_Of_Waves", "number_of_waves" },
  { "Reference:Gradient_Pattern", "gradient" },
  { "Reference:Granite_Pattern", "granite" },
  { "Reference:Height_Field", "height_field pot smooth water_level" },
  { "Reference:Hexagon_Pattern", "hexagon" },
  { "Reference:Hollow_Object_Modifier", "hollow" },
  { "Reference:Identifiers#Index_Entry_*", "identifier Identifiers" },
  { "Reference:Image_Map", "image_map" },
  { "Reference:Image_Map#Specifying_an_Image_Map", "exr gif hdr iff jpeg pgm png ppm sys tga tiff" },
  { "Reference:Image_Map#The_Filter_and_Transmit_Bitmap_Modifiers", "all alpha" },
  { "Reference:Image_Map#The_Gamma_Option", "bt2020 bt709 gamma" },
  { "Reference:Image_Map#Using_the_Alpha_Channel", "premultiplied" },
  { "Reference:Image_Pattern", "image_pattern use_alpha" },
  { "Reference:Include_Directive", "include" },
  { "Reference:Interior", "interior open" },
  { "Reference:Interior#Attenuation", "fade_color fade_colour" },
  { "Reference:Interior#Dispersion", "dispersion dispersion_samples" },
  { "Reference:Interior#Refraction", "ior refraction" },
  { "Reference:Interior#Simulated_Caustics", "caustics" },
  { "Reference:Interior_Texture", "interior_texture" },
  { "Reference:Intersection", "intersection" },
  { "Reference:Inverse_Object_Modifier", "inverse" },
  { "Reference:Isosurface", "accuracy all_intersections contained_by evaluate isosurface max_gradient max_trace polarity" },
  { "Reference:Julia_Fractal", "cube hypercomplex julia_fractal max_iteration precision pwr quaternion reciprocal slice sqr" },
  { "Reference:Julia_Fractal#Index_Entry_*", "fractal" },
  { "Reference:Lathe", "bezier_spline cubic_spline lathe linear_spline quadratic_spline" },
  { "Reference:Lemon", "lemon" },
  { "Reference:Leopard_Pattern", "leopard" },
  { "Reference:Light_Group", "global_lights light_group" },
  { "Reference:Light_Source", "light_source" },
  { "Reference:Light_Source#Area_Lights", "adaptive area_illumination area_light circular jitter orient" },
  { "Reference:Light_Source#Atmospheric_Attenuation", "media_attenuation" },
  { "Reference:Light_Source#Atmospheric_Media_Interaction", "media_interaction" },
  { "Reference:Light_Source#Light_Fading", "fade_distance fade_power" },
  { "Reference:Light_Source#Looks_Like", "looks_like" },
  { "Reference:Light_Source#Parallel_Lights", "parallel" },
  { "Reference:Light_Source#Projected_Through", "projected_through" },
  { "Reference:Light_Source#Shadowless_Lights", "shadowless" },
  { "Reference:Light_Source#Spotlights", "falloff point_at radius spotlight tightness" },
  { "Reference:Makegrass.inc#:~:text=*", "MakeBlade MakeGrassPatch MakePrairie" },
  { "Reference:Marble_Pattern", "marble" },
  { "Reference:Material", "material" },
  { "Reference:Math.inc#Index_Entry_*",
    "acosd adj_range adj_range2 asind atan2d clamp clip cosd Divergence even f_sqr fn_Divergence fn_Gradient fn_Gradient_Directional"
    " GetStats Gradient_Directional Gradient_Length Histogram max3 Mean min3 odd SetGradientAccuracy sgn sind Std_Dev tand VAngle VCos_Angle"
    " vCurl VDist VDot5D VEq VEq5D vGradient VLength5D VMin VNormalize5D VPerp_Adjust VPerp_To_Plane VPerp_To_Vector VPow VPow5D"
    " VProject_Axis VProject_Plane VRotation VSqr VWith_Len VZero VZero5D" },
  { "Reference:Math.inc#Vector_functions_and_macros:~:text=*", "VAngleD VMax VRotationD" },
  { "Reference:Media", "media" },
  { "Reference:Media#Index_Entry_*", "atmosphere" },
  { "Reference:Media_Types#Absorption", "absorption" },
  { "Reference:Media_Types#Scattering", "eccentricity extinction scattering" },
  { "Reference:Merge", "merge" },
  { "Reference:Mesh", "mesh" },
  { "Reference:Mesh#Solid_Mesh", "inside_vector" },
  { "Reference:Mesh2", "face_indices mesh2 normal_indices normal_vectors uv_indices vertex_vectors" },
  { "Reference:Meshmaker.inc#:~:text=*",
    "BuildSpline BuildWriteMesh2 CheckFileName Coons LInterpolate MSM Paramcalc Prism1 SweepSpline1 SweepSpline2 TwoVarSurf" },
  { "Reference:No_Image_Object_Modifier", "no_image" },
  { "Reference:No_Radiosity_Object_Modifier", "no_radiosity" },
  { "Reference:No_Reflection_Object_Modifier", "no_reflection" },
  { "Reference:No_Shadow_Object_Modifier", "no_shadow" },
  { "Reference:Normal", "normal" },
  { "Reference:Normal_Map", "normal_map" },
  { "Reference:Numeric_Expressions#Built-in_Variables", "input_file_name" },
  { "Reference:Numeric_Expressions#Functions", "atan atand function" },
  { "Reference:Numeric_Expressions#Index_Entry_*",
    "abs acos acosh asc asin asinh atan2 atanh bitwise_and bitwise_or bitwise_xor boolean ceil clock clock_delta clock_on cos cosh defined"
    " degrees dimension_size dimensions div exp false file_exists final_clock final_frame floor frame_number image_height image_width"
    " initial_clock initial_frame inside int ln log max min mod no off on pi pow radians rand seed select sin sinh sqrt strcmp strlen tan"
    " tanh tau true val vdot version vlength yes" },
  { "Reference:Object", "object" },
  { "Reference:Onion_Pattern", "onion" },
  { "Reference:Ovus", "ovus" },
  { "Reference:Parametric", "parametric precompute" },
  { "Reference:Pattern", "pattern" },
  { "Reference:Pattern_Modifiers", "control0 control1 major_radius mortar" },
  { "Reference:Pattern_Modifiers#Frequency_and_Phase", "frequency phase" },
  { "Reference:Pattern_Modifiers#Noise_Generators", "noise_generator" },
  { "Reference:Pattern_Modifiers#Waveforms", "cubic_wave poly_wave ramp_wave scallop_wave sine_wave triangle_wave" },
  { "Reference:Patterned_Textures", "texture_list" },
  { "Reference:Patterned_Textures#Material_Maps", "material_map" },
  { "Reference:Patterned_Textures#Texture_Maps", "texture_map" },
  { "Reference:Patterned_Textures#Tiles", "tile2 tiles" },
  { "Reference:Pavement_Pattern", "number_of_sides number_of_tiles pavement" },
  { "Reference:Photons", "photons" },
  { "Reference:Photons#Adaptive_Search_Radius", "expand_thresholds" },
  { "Reference:Photons#Autostop", "autostop" },
  { "Reference:Photons#Index_Entry_*", "spacing_multiplier" },
  { "Reference:Photons#Photon_Global_Settings", "gather spacing" },
  { "Reference:Photons#Shooting_Photons_at_an_Object", "collect pass_through target" },
  { "Reference:Pigment", "pigment" },
  { "Reference:Pigment#Quick_Color", "quick_color quick_colour" },
  { "Reference:Pigment_Map", "pigment_map" },
  { "Reference:Pigment_Pattern", "pigment_pattern" },
  { "Reference:Planar_Pattern", "planar" },
  { "Reference:Plane", "plane" },
  { "Reference:Poly", "poly" },
  { "Reference:Polygon", "polygon" },
  { "Reference:Polynomial", "polynomial xyz" },
  { "Reference:Potential_Pattern", "potential" },
  { "Reference:Prism", "conic_sweep linear_sweep prism" },
  { "Reference:Quadric", "quadric" },
  { "Reference:Quartic", "quartic" },
  { "Reference:Quilted_Pattern", "quilted" },
  { "Reference:Rad_def.inc#:~:text=*", "Rad_Settings" },
  { "Reference:Radial_Pattern", "radial" },
  { "Reference:Radiosity", "radiosity" },
  { "Reference:Radiosity#Importance", "importance" },
  { "Reference:Radiosity#Save_and_Load_Radiosity_Data", "load_file save_file" },
  { "Reference:Radiosity#always_sample", "always_sample" },
  { "Reference:Radiosity#brightness", "brightness" },
  { "Reference:Radiosity#count", "count" },
  { "Reference:Radiosity#error_bound", "error_bound" },
  { "Reference:Radiosity#gray_threshold", "gray_threshold grey_threshold" },
  { "Reference:Radiosity#low_error_factor", "low_error_factor" },
  { "Reference:Radiosity#max_sample", "max_sample" },
  { "Reference:Radiosity#maximum_reuse", "maximum_reuse" },
  { "Reference:Radiosity#minimum_reuse", "minimum_reuse" },
  { "Reference:Radiosity#nearest_count", "nearest_count" },
  { "Reference:Radiosity#pretrace_start_and_pretrace_end", "pretrace_end pretrace_start" },
  { "Reference:Radiosity#recursion_limit", "recursion_limit" },
  { "Reference:Rainbow", "arc_angle falloff_angle rainbow width" },
  { "Reference:Rand.inc#Index_Entry_*",
    "Prob Rand_Bernoulli Rand_Beta Rand_Binomial Rand_Cauchy Rand_Chi_Square Rand_Erlang Rand_Exp Rand_F_Dist Rand_Gamma Rand_Gauss Rand_Geo"
    " Rand_Lognormal Rand_Normal Rand_Pareto Rand_Poisson Rand_Spline Rand_Student Rand_Tri Rand_Weibull RRand SRand VRand VRand_In_Box"
    " VRand_In_Obj VRand_In_Sphere VRand_On_Sphere" },
  { "Reference:Ripples_Pattern", "ripples" },
  { "Reference:Sampling_Parameters_%26_Methods", "aa_level aa_threshold intervals method ratio samples" },
  { "Reference:Scaling_normals", "no_bump_scale" },
  { "Reference:Scene_Parsing_Options#Builtin_Includes", "builtin_includes" },
  { "Reference:Scene_Parsing_Options#Include_Header_File_Name", "include_header" },
  { "Reference:Scene_Parsing_Options#Index_Entry_*_ini-option", "Declare Version" },
  { "Reference:Scene_Parsing_Options#Library_Paths", "library_path" },
  { "Reference:Screen.inc#:~:text=*",
    "Reset_Camera Screen_Object Screen_Plane Set_Camera Set_Camera_Angle Set_Camera_Aspect Set_Camera_Aspect_Ratio Set_Camera_Location"
    " Set_Camera_Look_At Set_Camera_Sky Set_Camera_Zoom" },
  { "Reference:Shapes.inc#:~:text=*",
    "IsectN Round_Box Round_Box_Merge Round_Cone Round_Cone2 Round_Cone2_Merge Round_Cone3 Round_Cone3_Merge Round_Cone_Merge Round_Cylinder"
    " Round_Cylinder_Merge Smooth_Quad Wire_Box Wire_Box_Merge" },
  { "Reference:Shapes.inc#Index_Entry_*",
    "Align_Object Bevelled_Text Center_Object Circle_Text Connect_Spheres Extents HF_Cylinder HF_Sphere HF_Square HF_Torus Isect Quad"
    " Round_Box_Union Round_Cone2_Union Round_Cone3_Union Round_Cone_Union Round_Cylinder_Union Spheroid Supercone Supertorus Text_Space"
    " Text_Width Wedge Wire_Box_Union" },
  { "Reference:Shapes3.inc#:~:text=*",
    "Column_N Column_N_AB Egg_Shape Facetted_Egg Facetted_Egg_Shape Facetted_Sphere Half_Hollowed_Rounded_Cylinder1"
    " Half_Hollowed_Rounded_Cylinder2 Pyramid_N Pyramid_N_AB Ring_Sphere Round_Conic_Prism Round_Conic_Torus Round_Cylinder_Tube"
    " Round_N_Tube_Polygon Round_Pyramid_N_in Round_Pyramid_N_out Rounded_Tube Rounded_Tube_AB Segment_of_CylinderRing Segment_of_Object"
    " Segment_of_Torus" },
  { "Reference:Shell_Command_Options",
    "fatal_error_command post_frame_command post_scene_command pre_frame_command pre_scene_command user_abort_command" },
  { "Reference:Shell_Command_Options#Shell_Command_Return_Actions",
    "fatal_error_return post_frame_return post_scene_return pre_frame_return pre_scene_return user_abort_return" },
  { "Reference:Sky_Sphere", "sky_sphere" },
  { "Reference:Slope_Map", "slope_map" },
  { "Reference:Slope_Pattern", "altitude slope" },
  { "Reference:Smooth_Triangle", "smooth_triangle" },
  { "Reference:Sphere", "sphere" },
  { "Reference:Sphere_Sweep", "b_spline sphere_sweep tolerance" },
  { "Reference:Spherical_Pattern", "spherical" },
  { "Reference:Spiral1_Pattern", "spiral1" },
  { "Reference:Spiral1_Pattern#Index_Entry_*", "spiral" },
  { "Reference:Spiral2_Pattern", "spiral2" },
  { "Reference:Spline", "natural_spline spline" },
  { "Reference:Spotted_Pattern", "spotted" },
  { "Reference:Square_Pattern", "square" },
  { "Reference:Strings#Index_Entry_*", "chr concat datetime str Strings strlwr strupr substr vstr" },
  { "Reference:Strings#String_Functions", "now" },
  { "Reference:Strings.inc#:~:text=*", "CRGBFTStr Smooth_Triangle_Str" },
  { "Reference:Strings.inc#Index_Entry_*", "CRGBStr Parse_String Triangle_Str" },
  { "Reference:Strings.inc#Index_Entry_*_short_form", "VStr2D" },
  { "Reference:Sturm_Object_Modifier", "sturm" },
  { "Reference:Sunpos.inc#Index_Entry_*", "sunpos" },
  { "Reference:Superquadric_Ellipsoid", "superellipsoid" },
  { "Reference:Superquadric_Ellipsoid#Index_Entry_*", "superquadric" },
  { "Reference:Surface_of_Revolution", "sor" },
  { "Reference:Text", "text ttf" },
  { "Reference:Text_Output_Options#Console_Text_Output",
    "all_console debug_console fatal_console render_console statistic_console warning_console" },
  { "Reference:Text_Output_Options#Directing_Text_Streams_to_Files",
    "all_file append_file debug_file fatal_file render_file statistic_file warning_file" },
  { "Reference:Text_Output_Options#Index_Entry_*", "streams" },
  { "Reference:Text_Output_Options#Warning_Level", "warning_level" },
  { "Reference:Texture", "texture" },
  { "Reference:Textures.inc#Index_Entry_*", "Hex_Tiles_Ptrn Irregular_Bricks_Ptrn Star_Ptrn Tiles_Ptrn" },
  { "Reference:Tiling_Pattern", "tiling" },
  { "Reference:Torus", "torus" },
  { "Reference:Tracing_Options#Anti-Aliasing_Options",
    "antialias antialias_confidence antialias_depth antialias_gamma antialias_threshold jitter_amount" },
  { "Reference:Tracing_Options#Automatic_Bounding_Control", "bounding bounding_threshold" },
  { "Reference:Tracing_Options#BSP_Bounding",
    "bounding_method BSP_BaseAccessCost BSP_ChildAccessCost BSP_ISectCost BSP_MaxDepth BSP_MissChance" },
  { "Reference:Tracing_Options#Index_Entry_*", "BSP" },
  { "Reference:Tracing_Options#Index_Entry_*_ini-option", "Jitter Light_Buffer Vista_Buffer" },
  { "Reference:Tracing_Options#Quality_Settings", "quality" },
  { "Reference:Tracing_Options#Radiosity_High_Reproducibility", "high_reproducibility" },
  { "Reference:Tracing_Options#Radiosity_Load_and_Save", "radiosity_file_name radiosity_from_file radiosity_to_file" },
  { "Reference:Tracing_Options#Radiosity_Vain_Pretrace", "radiosity_vain_pretrace" },
  { "Reference:Tracing_Options#Removing_User_Bounding", "remove_bounds split_unions" },
  { "Reference:Tracing_Options#Render_Block_Size", "render_block_size" },
  { "Reference:Tracing_Options#Render_Block_Step", "render_block_step" },
  { "Reference:Tracing_Options#Render_Pattern", "render_pattern" },
  { "Reference:Tracing_Options#Sampling_Methods_Synopsis", "sampling_method" },
  { "Reference:Tracing_Options#Stochastic_Seed", "stochastic_seed" },
  { "Reference:Tracing_Options#Symmetric_MultiProcessing", "work_threads" },
  { "Reference:Transformations", "transform" },
  { "Reference:Transformations#Matrix", "matrix" },
  { "Reference:Transformations#Rotate", "rotate" },
  { "Reference:Transformations#Scale", "scale" },
  { "Reference:Transformations#Translate", "translate" },
  { "Reference:Transforms.inc#:~:text=*", "vinv_transform" },
  { "Reference:Transforms.inc#Index_Entry_*",
    "Align_Trans Axial_Scale_Trans Axis_Rotate_Trans Center_Trans Matrix_Trans Point_At_Trans Reorient_Trans Rotate_Around_Trans Shear_Trans"
    " spline_trans vtransform" },
  { "Reference:Triangle", "triangle" },
  { "Reference:Triangular_Pattern", "triangular" },
  { "Reference:UV_Mapping", "uv_mapping" },
  { "Reference:UV_Mapping#UV_Vectors", "uv_vectors" },
  { "Reference:Union", "composite union" },
  { "Reference:Union#Split_Union", "split_union" },
  { "Reference:User_Defined_Macros#Index_Entry_*", "Macros" },
  { "Reference:User_Defined_Macros#Optional_Parameters", "optional" },
  { "Reference:User_Defined_Macros#The_macro_Directive", "macro" },
  { "Reference:User_Message_Directives", "debug error" },
  { "Reference:User_Message_Directives#Text_Message_Streams", "render statistics warning" },
  { "Reference:Vector_Expressions#Built-in_Constants", "t u v x y z" },
  { "Reference:Vector_Expressions#Index_Entry_*", "max_extent min_extent trace vaxis_rotate vcross Vector vnormalize vrotate vturbulence" },
  { "Reference:Warp", "warp" },
  { "Reference:Warp#Black_Hole_Warp", "black_hole" },
  { "Reference:Warp#Lambda", "lambda" },
  { "Reference:Warp#Mapping_using_warps", "dist_exp orientation toroidal" },
  { "Reference:Warp#Octaves", "octaves" },
  { "Reference:Warp#Omega", "omega" },
  { "Reference:Warp#Repeat_Warp", "flip offset repeat" },
  { "Reference:Warp#Turbulence", "turbulence" },
  { "Reference:Waves_Pattern", "waves" },
  { "Reference:Wood_Pattern", "wood" },
  { "Reference:Wrinkles_Pattern", "wrinkles" },
// the table ends here
} ;

const size_t            HelpPlaceCount = sizeof (HelpPlaces) / sizeof (HelpPlaces [0]) ;

}
