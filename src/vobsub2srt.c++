/*
 *  VobSub2SRT is a simple command line program to convert .idx/.sub subtitles
 *  into .srt text subtitles by using OCR (tesseract). See README.
 *
 *  Copyright (C) 2010-2016 Rüdiger Sonderfeld <ruediger@c-plusplus.de>
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 3 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

// MPlayer stuff
extern "C" {
#include "mp_msg.h" // mplayer message framework
#include "vobsub.h"
#include "spudec.h"
}

// Tesseract OCR
#include "tesseract/baseapi.h"
#ifdef CONFIG_TESSERACT_NAMESPACE
#include "tesseract/version.h"
#else
#define _OLD_API_
#endif

#include <iostream>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <climits> //for UINT_MAX
#include <stdint.h>
#include <vector>
using namespace std;

#include "langcodes.h++"
#include "cmd_options.h++"

typedef void* vob_t;
typedef void* spu_t;

// helper struct for caching and fixing end_pts in some cases
struct sub_text_t {
  sub_text_t(unsigned start_pts, unsigned end_pts, char const *text)
    : start_pts(start_pts), end_pts(end_pts), text(text)
  { }
  uint32_t start_pts, end_pts;
  char const *text;
};

/** Converts time stamp in pts format to a string containing the time stamp for the srt format
 *
 * pts (presentation time stamp) is given with a 90kHz resolution (1/90 ms).
 * srt expects a time stamp as  HH:MM:SS:MS.
 */
//TODO: clamp snprintf to 99h to avoid overflow from a inconsistent/malformed PTS
std::string pts2srt(uint64_t pts) {
  uint64_t ms = pts/90u;
  unsigned const h = ms / (3600 * 1000);
  ms -= h * 3600 * 1000;
  unsigned const m = ms / (60 * 1000);
  ms -= m * 60 * 1000;
  unsigned const s = ms / 1000;
  ms %= 1000;

  enum { length = sizeof("HH:MM:SS,MSS") };
  char buf[32];
  snprintf(buf, length, "%02d:%02d:%02d,%03ld", h, m, s, ms);
  return std::string(buf);
}

/// Dumps the image data to <subtitlename>-<subtitleid>.pgm in Netbpm PGM format
void dump_pgm(std::string const &filename, unsigned counter, unsigned width, unsigned height,
              unsigned stride, unsigned char const *image, size_t image_size) {

  char buf[500];
  snprintf(buf, sizeof(buf), "%s-%04u.pgm", filename.c_str(), counter);
  FILE *pgm = fopen(buf, "wb");
  if(pgm) {
    fprintf(pgm, "P5\n%u %u %u\n", width, height, 255u);
    for(unsigned i = 0; i < image_size; i += stride) {
      fwrite(image + i, 1, width, pgm);
    }
    fclose(pgm);
  }
}

#ifndef _OLD_API_
using namespace tesseract;
TessBaseAPI tess_base_api;
#endif


int main(int argc, char **argv) {
  bool dump_images = false;
  bool verb = false;
  bool vverb = false;
  bool list_languages = false;
  std::string ifo_file;
  std::string subname;
  std::string lang;
  std::string tess_lang_user;
  std::string blacklist;
  std::string tesseract_data_path;
  int index = -1;
  int y_threshold = 0;
  int min_width = 8;
  int min_height = 8;

  {
    /************************************************************************************
     * Any option added here should be added to doc/vobsub2srt.1 and doc/completion.sh! *
     ************************************************************************************/
    cmd_options opts;
    opts.
      add_option("dump-images", dump_images, "dump subtitles as image files (<subname>-<number>.pgm).").
      add_option("verbose", verb, "shows the subtitle text as it's decoded.", 'v').
      add_option("ifo", ifo_file, "name of the ifo file. default: tries to open <subname>.ifo. ifo file is optional!").
      add_option("vverbose", vverb, "extra SPUdec debug information.", 'd').
      add_option("lang", lang, "language to select", 'l').
      add_option("langlist", list_languages, "list languages and exit").
      add_option("index", index, "subtitle index", 'i').
      add_option("tesseract-lang", tess_lang_user, "set tesseract language (Default: auto detect)").
      add_option("tesseract-data", tesseract_data_path, "path to tesseract data (Default: TESSDATA_PREFIX env variable or default installed tessdata directory)").
      add_option("blacklist", blacklist, "Character blacklist to improve the OCR (e.g. \"|\\/`_~<>\")").
      add_option("y-threshold", y_threshold, "Y (luminance) threshold below which colors treated as black (Default: 0)").
      add_option("min-width", min_width, "Minimum width in pixels to consider a subpicture for OCR").
      add_option("min-height", min_height, "Minimum height in pixels to consider a subpicture for OCR").
      add_unnamed(subname, "subname", "name of the subtitle files WITHOUT .idx/.sub ending! (REQUIRED)");
    if(not opts.parse_cmd(argc, argv) || subname.empty()) {
      cerr << "ERROR: Invalid arguments/no subtitles given.\n";
      return 1;
    }
    if (min_width < 8 || min_height < 8 || min_width > 720 || min_height > 576) {
      cerr << "ERROR: Invalid min_width/min_height. May not exceed 720x576 or less than 8, got min_width "
	   << min_width <<", min_height " << min_height << '\n';
      return 1;
    }
  }

  // Init the mplayer part
  verbose = verb; // mplayer verbose level
  if (vverb) verbose = 3; // MSGT_DBG3 level verbosity. useful terminal spam
  mp_msg_init();

  // Set Y threshold from command-line arg only if given
  if (y_threshold) {
    cout << "Using Y palette threshold: " << y_threshold << "\n";
  }

  // Open the sub/idx subtitles
  spu_t spu;
  vob_t vob = vobsub_open(subname.c_str(), ifo_file.empty() ? 0x0 : ifo_file.c_str(), 1, y_threshold, &spu);
  if(not vob or vobsub_get_indexes_count(vob) == 0) {
    cerr << "Couldn't open VobSub files '" << subname << ".idx/.sub'\n";
    if (vob) vobsub_close(vob);
    if (spu) spudec_free(spu);
    return 1;
  }

  // list languages and exit
  if(list_languages) {
    cout << "Languages:\n";
    for(size_t i = 0; i < vobsub_get_indexes_count(vob); ++i) {
      char const *const id = vobsub_get_id(vob, i);
      cout << i << ": " << (id ? id : "(no id)") << '\n';
    }
    return 0;
  }

  // Handle stream Ids and language

  if(not lang.empty() and index >= 0) {
    cerr << "Setting both lang and index not supported.\n";
    spudec_free(spu);
    vobsub_close(vob);
    return 1;
  }

  // language setup
  char const *tess_lang = "eng"; /* should autodetect unless no langs installed or tessdata path unset */
  /* old C++ doesn't have nullptr, so populate it. */
  if (!tess_lang_user.empty()) tess_lang = tess_lang_user.c_str();
  if(not lang.empty()) {
    if(vobsub_set_from_lang(vob, lang.c_str()) < 0) {
      cerr << "No matching language for '" << lang << "' found! (Trying to use default)\n";
    }
    else if(tess_lang_user.empty()) {
      // convert two letter lang code into three letter lang code (required by tesseract)
      char const *const lang3 = iso639_1_to_639_3(lang.c_str());
      if(lang3) {
        tess_lang = lang3;
      }
    }
  }
  else {
    if(index >= 0) {
      if(static_cast<unsigned>(index) >= vobsub_get_indexes_count(vob)) {
        cerr << "Index argument out of range: " << index << " ("
             << vobsub_get_indexes_count(vob) << ")\n";
	if ((vob) != NULL)
	free(vob);
	if ((spu) != NULL)
	free(spu);
        return 1;
      }
      vobsub_id = index;
    }

    if(vobsub_id >= 0) { // try to set correct tesseract lang for default stream
      char const *const lang1 = vobsub_get_id(vob, vobsub_id);
      if(lang1 and tess_lang_user.empty()) {
        char const *const lang3 = iso639_1_to_639_3(lang1);
        if(lang3) {
          tess_lang = lang3;
        }
      }
    }
  }

  // Init Tesseract
  char const *tess_path = getenv("TESSDATA_PREFIX");
  if (tesseract_data_path != "") {
    tess_path = tesseract_data_path.c_str();
  } // todo: check for error.

#ifndef _OLD_API_
  if(tess_base_api.Init(tess_path, tess_lang) == -1) {
    cerr << "Failed to initialize tesseract (OCR).\n";
    spudec_free(spu);
    vobsub_close(vob);
    return 1;
  }
  if(!blacklist.empty()) {
    tess_base_api.SetVariable("tessedit_char_blacklist", blacklist.c_str());
  } else {
    tess_base_api.SetVariable("tessedit_char_blacklist", "|"); // pipes don't belong in stdout nor is it a letter
  }
#else
  TessBaseAPI::SimpleInit(tess_path, tess_lang, false); // evil workaround for old systems, only fires on Tesseract 2.0x or lower
    if(!blacklist.empty()) {
      TessBaseAPI::SetVariable("tessedit_char_blacklist", blacklist.c_str());
    } else {
      TessBaseAPI::SetVariable("tessedit_char_blacklist", "|");
    }
    TessBaseAPI::SetVariable("tessedit_fix_fuzzy_spaces", "0"); // SIGABRT/SEGV unless these three are on for Tesseract 2.04
								// Still happens on Tesseract 2.03 occasionally.
    TessBaseAPI::SetVariable("tessedit_flip_0O", "0");
    TessBaseAPI::SetVariable("unlv_tilde_crunching", "0");
#endif

  // Open srt output file
  string const srt_filename = subname + ".srt";
  FILE *srtout = fopen(srt_filename.c_str(), "w");
  if(not srtout) {
    perror("could not open .srt file.");
    return 1;
  }

  // Read subtitles and convert
  void *packet;
  int timestamp; // pts100
  int len;
  unsigned int last_start_pts = 0;
  unsigned sub_counter = 1;
  vector<sub_text_t> conv_subs;
  conv_subs.reserve(200); // TODO better estimate (text could be truncated if this buffer is too small)
  while( (len = vobsub_get_next_packet(vob, &packet, &timestamp)) > 0) {
    if(timestamp >= 0) {
      spudec_assemble(spu, reinterpret_cast<unsigned char*>(packet), len, timestamp);
      spudec_heartbeat(spu, timestamp);
      unsigned char const *image;
      size_t image_size;
      unsigned width, height, stride, start_pts, end_pts, start_col, start_row;
      spudec_get_data(spu, &image, &image_size, &width, &height, &stride,
		      &start_pts, &end_pts, &start_col, &start_row);

      // skip this packet if it is another packet of a subtitle that
      // was decoded from multiple mpeg packets.
      if (start_pts == last_start_pts) {
	if (verb || vverb) cerr << "WARNING: possible skipped dialogue at line " << sub_counter << "\n";
        continue;
      }
      last_start_pts = start_pts;

      if(width < (unsigned)min_width || height < (unsigned)min_height) {
	if(width == 8 && height == 7) {
	  cerr << "Blank (clear screen indicator) subtitle skipped at line "
	       << sub_counter << ".\n";
	  continue;
	} else {
	  cerr << "WARNING: Image too small " << sub_counter << ", size: " << image_size << " bytes, "
	       << width << "x" << height << " pixels, expected at least " << min_width << "x" << min_height << "\n";
	  continue;
	}
      }

      if((verb || vverb) and static_cast<unsigned>(timestamp) != start_pts) {
        cerr << sub_counter << ": time stamp from .idx (" << timestamp
             << ") doesn't match time stamp from .sub ("
             << start_pts << ")\n";
      }

      if(dump_images) {
        dump_pgm(subname, sub_counter, width, height, stride, image, image_size);
      }
      
#ifndef _OLD_API_
      char *text = tess_base_api.TesseractRect(image, 1, stride, 0, 0, width, height);
#else
      char *text = TessBaseAPI::TesseractRect(image, 1, stride, 0, 0, width, height);
#endif
      if(not text) {
        cerr << "ERROR: OCR failed for " << sub_counter << '\n';
        char const errormsg[] = "VobSub2SRT ERROR: OCR failure!";
        // using raw memory is evil but that's the way Tesseract works
        // If we switch to C++11 we can use unique_ptr.
        text = new char[sizeof(errormsg)];
        memcpy(text, errormsg, sizeof(errormsg));
      }
      else {
          size_t size = strlen(text);
          while (size > 0 and isspace(text[--size])) {
              text[size] = '\0';
          }
      }
      if(verb || vverb) {
        cout << sub_counter << " Text: " << text << endl;
      }

      conv_subs.push_back(sub_text_t(start_pts, end_pts, text));
      if (verbose && vverb) {
      cerr << "DEBUG: bbox:\nstart_col: " << start_col << ", start_row: " << start_row
	   << "\tend_col: " << (start_col + width - 1) << ", end_row: " << (start_row + height - 1) << '\n';
      }
      ++sub_counter;
    }
  }

  // write the file, fixing end_pts when needed
  for(unsigned i = 0; i < conv_subs.size(); ++i) {
    if(conv_subs[i].end_pts == UINT_MAX && i+1 < conv_subs.size())
      conv_subs[i].end_pts = conv_subs[i+1].start_pts;

    fprintf(srtout, "%u\n%s --> %s\n%s\n\n", i+1, pts2srt(conv_subs[i].start_pts).c_str(),
            pts2srt(conv_subs[i].end_pts).c_str(), conv_subs[i].text);

   delete[]conv_subs[i].text;
   // conv_subs[i].text = 0x0; (without this appears to speed things up)
  }

  string tessver = "?";
#ifndef _OLD_API_
  const char* get_datapath = tess_base_api.GetDatapath();
  if (tess_path == NULL) tess_path = get_datapath;
  tessver = TESSERACT_VERSION_STR;
#else
  tessver = "err: no version info. Likely Tesseract 2";
#endif

  if (srtout != NULL) {
    fclose(srtout);

#ifndef _OLD_API_
    cout << "Wrote Subtitles to '" << srt_filename << "' using Tesseract " << tessver << " with data located at: " << tess_path << endl;
#else
    if (tess_path == NULL)
      tess_path = "unknown. Tesseract 2 has no internal version information in its API.\n";
    cout << "Wrote Subtitles to '" << srt_filename << "' using Tesseract " << tessver << " with data located at: " << tess_path << endl;
#endif

#ifndef _OLD_API_
    tess_base_api.End();
#else
    TessBaseAPI::End();
#endif
  } else {
    cerr << "Failed to write SRT: '" << srt_filename << "'\n";
  }
  cout << "Done.\n";
  if (vob != NULL) vobsub_close(vob);
  if (spu != NULL) spudec_free(spu);
  mp_msg_uninit();
}
