#pragma once
#include <cstdio>
#include <cstring>
#include <string>

// File names of the automatic saves, e.g. "Auto Atreides Tuono-Becken 24 Dez 21h05". Pure text logic, no game
// access, so it can be tested on its own.
//
// Rules: ASCII only (the game's fonts and the ANSI file functions), none of \ / : * ? " < > | and NO DOT:
// the game cuts the name in its load list at the FIRST dot and then would not find the file.
namespace autoSaveName
{
  const size_t kMaxMapLength = 24; // keeps the whole name short enough for the load list

  // One character of a game text -> ASCII ("" = leave out).
  inline const char* ascii(wchar_t c, char (&buf)[2])
  {
    switch (c)
    {
    case 0xE4: return "ae"; case 0xF6: return "oe"; case 0xFC: return "ue"; case 0xDF: return "ss";
    case 0xC4: return "Ae"; case 0xD6: return "Oe"; case 0xDC: return "Ue";
    case 0xE0: case 0xE1: case 0xE2: return "a";
    case 0xE8: case 0xE9: case 0xEA: return "e";
    }
    bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ' ' || c == '-';
    if (c == '_' )
      c = ' ', ok = true;
    if (!ok)
      return "";
    buf[0] = char(c), buf[1] = 0;
    return buf;
  }

  // Only allowed characters, single spaces, at most maxLength characters (cut at a word if possible).
  inline std::string clean(const std::wstring& text, size_t maxLength = kMaxMapLength)
  {
    std::string out;
    for (wchar_t c : text)
    {
      char buf[2];
      const char* a = ascii(c, buf);
      if (a[0] == ' ' && (out.empty() || out.back() == ' '))
        continue;
      out += a;
    }
    if (out.size() > maxLength)
    {
      size_t space = out.rfind(' ', maxLength);
      out.resize(space != std::string::npos && space >= maxLength / 2 ? space : maxLength);
    }
    while (!out.empty() && (out.back() == ' ' || out.back() == '-'))
      out.pop_back();
    return out;
  }

  // "#T5 JF The Cauldron S LOD2" -> "#T5"; "" without such a tag.
  inline std::string tagOf(const std::string& map)
  {
    if (map.empty() || map[0] != '#')
      return "";
    return map.substr(0, map.find_first_of(" _"));
  }

  // Campaign maps the game has no display name for (our own words).
  inline const char* specialMission(const std::string& tag, bool german)
  {
    struct Entry { const char* tag; const char* en; const char* de; };
    static const Entry entries[] = {
      { "#A1", "Caladan", "Caladan" },
      { "#A2", "Draconis IV", "Draconis IV" },
      { "#A3", "Giedi Prime", "Giedi Prime" },
      { "#C1", "Civil War", "Buergerkrieg" },
      { "#D1", "Homeworld Defence", "Heimatverteidigung" },
      { "#D2", "Homeworld Defence", "Heimatverteidigung" },
      { "#V1", "Homeworld Defence", "Heimatverteidigung" },
      { "#E1", "Final Mission", "Endmission" },
      { "#H1", "Heighliner", "Heighliner" },
      { "#H2", "Heighliner", "Heighliner" },
      { "#H3", "Heighliner", "Heighliner" },
      { "#T1", "Harkonnen Landing", "Harkonnen-Landezone" },
      { "#T31", "Ordos Landing", "Ordos-Landezone" },
      { "#T33", "Atreides Landing", "Atreides-Landezone" },
      { "#U1", "First Mission", "Erste Mission" },
      { "#U2", "First Mission", "Erste Mission" },
      { "#U3", "First Mission", "Erste Mission" },
      { "#X1", "Tutorial", "Training" },
    };
    for (const Entry& e : entries)
      if (tag == e.tag)
        return german ? e.de : e.en;
    return nullptr;
  }

  // gameName: the game's own display name of the map, or null / "ERR: ..." if it has none.
  inline std::string mapLabel(const std::string& map, const wchar_t* gameName, bool german)
  {
    if (gameName && wcsncmp(gameName, L"ERR:", 4) != 0)
    {
      std::string name = clean(gameName);
      if (!name.empty())
        return name;
    }
    std::string tag = tagOf(map);
    if (const char* special = specialMission(tag, german))
      return special;
    // Own maps: the folder name without the tag.
    std::string rest = map.substr(tag.size());
    std::string name = clean(std::wstring(rest.begin(), rest.end()));
    return name.empty() ? (german ? "Karte" : "Map") : name;
  }

  inline const char* houseName(int house)
  {
    return house == 0 ? "Atreides" : house == 1 ? "Ordos" : house == 2 ? "Harkonnen" : "";
  }

  // Same for all saves of one battle; the time is added behind it.
  inline std::string battleName(int house, const std::string& mapLabelText)
  {
    std::string h = houseName(house);
    return "Auto " + (h.empty() ? "" : h + " ") + mapLabelText;
  }

  inline std::string timeText(int day, int month, int hour, int minute, bool german)
  {
    static const char* const en[] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
    static const char* const de[] = { "Jan", "Feb", "Mrz", "Apr", "Mai", "Jun", "Jul", "Aug", "Sep", "Okt", "Nov", "Dez" };
    char buf[32];
    snprintf(buf, sizeof(buf), "%02d %s %02dh%02d", day, (german ? de : en)[(month + 11) % 12], hour, minute);
    return buf;
  }
}
