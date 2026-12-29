/* -*- c++ -*- */
/*
 * Gqrx SDR: Software defined radio receiver
 *           https://gqrx.dk/
 *
 * Gqrx is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3, or (at your option)
 * any later version.
 *
 * Gqrx is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Gqrx; see the file COPYING.  If not, write to
 * the Free Software Foundation, Inc., 51 Franklin Street,
 * Boston, MA 02110-1301, USA.
 */
#include "input/file_source.h"
#include "input/soapy_source.h"

/* Remove one level of quotes from a string and split it if sep is not 0 */
static std::vector<std::string> unquote(const std::string &s, char sep)
{
    std::vector<std::string> parts(1);
    bool quoted = false;

    for (size_t i = 0; i < s.size(); i++)
    {
        if (s[i] == '\'')
            quoted = !quoted;
        else if (s[i] == '\\' && quoted && i + 1 < s.size())
            parts.back() += s[++i];
        else if (s[i] == sep && sep != 0 && !quoted)
            parts.emplace_back();
        else
            parts.back() += s[i];
    }
    return parts;
}

iq_source::args iq_source::parse_args(const std::string &devstr)
{
    args result;
    std::string s = devstr;

    // the whole string is quoted if it contains spaces
    if (s.size() > 1 && s.front() == '\'' && s.back() == '\'')
        s = unquote(s, 0)[0];

    for (auto &part : unquote(s, ','))
    {
        size_t eq = part.find('=');
        std::string key = part.substr(0, eq);
        std::string value = eq == std::string::npos ? "" : part.substr(eq + 1);

        key.erase(0, key.find_first_not_of(' '));
        // values can be quoted twice, see receiver::escape_filename()
        if (value.size() > 1 && value.front() == '\'' && value.back() == '\'')
            value = unquote(value, 0)[0];
        if (!key.empty())
            result[key] = value;
    }
    return result;
}

std::unique_ptr<iq_source> iq_source::make(const std::string &devstr)
{
    args a = parse_args(devstr);

    if (a.count("file"))
        return std::unique_ptr<iq_source>(new file_source(a));
    return std::unique_ptr<iq_source>(new soapy_source(a));
}

std::unique_ptr<iq_source> iq_source::make_null()
{
    return std::unique_ptr<iq_source>(new file_source({{"rate", "96000"}}));
}
