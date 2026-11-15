#pragma once

#include <cstring>

#define FOOTNOTE_NUMBER_LEN 32
#define FOOTNOTE_HREF_LEN 96

struct FootnoteEntry {
  char number[FOOTNOTE_NUMBER_LEN];
  char href[FOOTNOTE_HREF_LEN];

  // Zero the whole buffers: Page::serialize writes all of number and href, not just the string.
  FootnoteEntry() : number{}, href{} {}
};
