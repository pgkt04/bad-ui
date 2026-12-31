#pragma once

#include "ui_defs.h"

#include <list>
#include <string>

// Keep recently used native faces and their measurements across demo frames.
template<class Face>
class demo_fonts
{
  struct measurement
  {
    std::string text;
    float width;
  };

  struct entry
  {
    std::string family;
    int size;
    bool bold, italic;
    Face face;
    measurement widths[256];

    template<class... Args>
    entry(ui_font font, Args... args)
      : family(font.m_family), size(font.m_size), bold(font.m_bold), italic(font.m_italic), face(font, args...) {}

    bool matches(ui_font font) const
    {
      return size == font.m_size && bold == font.m_bold && italic == font.m_italic && family == font.m_family;
    }
  };

  std::list<entry> m_faces;

public:
  demo_fonts() = default;
  demo_fonts(const demo_fonts&) = delete;
  demo_fonts& operator=(const demo_fonts&) = delete;

  template<class... Args>
  float select(ui_font font, Args... args)
  {
    for (auto it = m_faces.begin(); it != m_faces.end(); ++it)
    {
      if (it->matches(font))
      {
        if (it != m_faces.begin())
          m_faces.splice(m_faces.begin(), m_faces, it);
        return it->face.height;
      }
    }

    if (m_faces.size() == 32)
      m_faces.pop_back();
    m_faces.emplace_front(font, args...);
    return current().height;
  }

  Face& current() { return m_faces.front().face; }
  void clear() { m_faces.clear(); }

  float measure(const char* text)
  {
    // Direct mapping bounds churn from changing counters. Compare contents on
    // every hit, including strings formatted in place at the same address.
    unsigned hash = 5381;
    const char* end = text;
    while (*end)
      hash = hash * 33u + static_cast<unsigned char>(*end++);

    if (end - text > 256)
      return current().measure(text);

    auto& slot = m_faces.front().widths[hash % 256];
    if (slot.text != text)
    {
      slot.text.assign(text, end);
      slot.width = current().measure(text);
    }
    return slot.width;
  }
};
