/*
 *  This file is part of vobsub2srt
 *
 *  Copyright (C) 2010-2016 Rüdiger Sonderfeld <ruediger@c-plusplus.de>
 *  Copyright (C) 2026 Christopher Ogloff <chris.ogloff@gmail.com> (ISO-639-2/B)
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

#ifndef LANGCODES_HXX
#define LANGCODES_HXX

#include <optional>
#include <string>

/// Converts ISO 639-1 language code (two letter) to ISO 639-3 language code (three letter)
char const *iso639_1_to_639_3(char const *lang);

/// Converts an ISO-639-2/B language code (three letter) to its ISO-639-3 equivalent.
/// Returns nullptr unless the code is one of the few 639-2/B codes that differ from 639-3.
char const *iso639_2_to_639_3(char const *lang);

/** Map a stream language tag (ISO-639-1, ISO-639-2/B or ISO-639-3) to a Tesseract
  * language code (ISO-639-3). Returns nullopt for placeholder codes ("und" etc.)
  * and unknown two-letter tags. placeholder is set true when the tag is a
  * placeholder/special ISO-639-3 code with no meaningful Tesseract counterpart. */
std::optional<std::string> tess_lang_from_tag(std::string const &tag, bool &placeholder);

/// Prints valid stream index numbers and language codes to be used with --index or
/// --lang when run with --langlist. Returns -1 if fmt_ctx is null
struct AVFormatContext;
int list_streams(AVFormatContext* fmt_ctx);

#endif
