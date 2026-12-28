#pragma once
#include <cstdio>
#include <cstring>
#include <string>

// File names of the automatic saves, e.g. "Atreides Aprit Chard 27-12 12h15". Pure text logic, no game
// access, so it can be tested on its own.
//
// Rules: ASCII only (the game's fonts and the ANSI file functions), none of \ / : * ? " < > | and NO DOT:
// the game cuts the name in its load list at the FIRST dot and then would not find the file.
namespace autoSaveName
{
  const size_t kMaxMapLength = 24; // fileName() cuts further to what fits the menu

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

  // Same for all saves of one battle. Only for our own list (which saves belong together), never shortened.
  inline std::string battleName(int house, const std::string& mapLabelText)
  {
    std::string h = houseName(house);
    return (h.empty() ? "" : h + " ") + mapLabelText;
  }

  // Day-month and time: "27-12 12h15".
  inline std::string timeText(int day, int month, int hour, int minute)
  {
    char buf[32];
    snprintf(buf, sizeof(buf), "%02d-%02d %02dh%02d", day, month, hour, minute);
    return buf;
  }

  // Width of a text in the save menu, in pixels at 2560x1440 (the game scales font and field together).
  // Glyph widths from DejaVu Sans, scaled to a screenshot of the menu; the game's space is wider.
  const int kFieldWidth = 740; // the name field (728 px); textWidth() measures about 2 % too wide
  inline int textWidth(const std::string& text)
  {
    static const int upper[] = { 27, 27, 27, 30, 25, 23, 30, 29, 12, 12, 26, 22, 34, 29, 31, 24, 31, 27, 25, 24, 29, 27, 39, 27, 24, 27 };
    static const int lower[] = { 24, 25, 22, 25, 24, 14, 25, 25, 11, 11, 23, 11, 38, 25, 24, 25, 25, 16, 20, 15, 25, 23, 32, 23, 23, 21 };
    int width = 0;
    for (char c : text)
      width += c >= 'A' && c <= 'Z' ? upper[c - 'A'] : c >= 'a' && c <= 'z' ? lower[c - 'a'] : c == ' ' ? 31 : c == '-' ? 14 : 25;
    return width;
  }

  // The file name without ".igs", made to fit the name field: "Atreides Aprit Chard 27-12 12h15".
  // Too wide: short house name ("Hark Tuono-Becken 27-12 12h15"), then the map name is cut as well.
  inline std::string fileName(int house, const std::string& mapLabelText, const std::string& time)
  {
    std::string name = battleName(house, mapLabelText) + " " + time;
    if (textWidth(name) <= kFieldWidth)
      return name;
    const std::string h = house == 0 ? "Atr " : house == 1 ? "Ord " : house == 2 ? "Hark " : "";
    std::string map = mapLabelText;
    while (map.size() > 1 && textWidth(h + map + " " + time) > kFieldWidth)
    {
      map.pop_back();
      while (map.size() > 1 && (map.back() == ' ' || map.back() == '-'))
        map.pop_back();
    }
    return h + map + " " + time;
  }
}
