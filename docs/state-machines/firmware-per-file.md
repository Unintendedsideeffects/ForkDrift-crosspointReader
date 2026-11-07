# Firmware implicit state machines: per-file read

One section per file for all 797 first-party firmware and SDK files (no file skipped). Produced by ten read-only agy (Gemini 3.8 Flash) runs, 2026-11-07, each reading every line of its share; see [README.md](README.md) for the method and its known gaps. Kinds are defined in the README.

### lib/EpdFont/EpdFont.cpp
lines: 234   read: full
- [EDGE] EpdFont::getTextBounds::prevCp (line 24, 49, 69) — states: 0 → codepoint. Reset at L24, set at L69 after each glyph. Gates pairwise kerning calculation between consecutive glyphs in getTextBounds().

### lib/EpdFont/EpdFont.h
lines: 26   read: full
- none

### lib/EpdFont/EpdFontData.h
lines: 151   read: full
- none

### lib/EpdFont/EpdFontFamily.cpp
lines: 49   read: full
- none

### lib/EpdFont/EpdFontFamily.h
lines: 38   read: full
- none

### lib/EpdFont/FontDecompressor.cpp
lines: 531   read: full
- see lib/EpdFont/FontDecompressor.h
- [LOCAL-LOOP] FontDecompressor::prewarmCache::needed (line 293-356) — bitmask and glyph list driving multi-group extraction loop during font cache prewarming.

### lib/EpdFont/FontDecompressor.h
lines: 92   read: full
- [NULLABLE] FontDecompressor::hotGroupFont, hotGroupIndex, hotGroup (line 73, 74, 78) — states: nullptr/empty → populated. Set at FontDecompressor.cpp:115 on cache miss, cleared at FontDecompressor.cpp:24 in clearCache(). MRU single-group cache gating whether a glyph group requires inflate decompression.
- [NULLABLE] FontDecompressor::pageSlots, pageSlotCount (line 68, 69) — states: empty (0) → populated (up to 4). Populated during prewarmCache(), cleared in clearCache(). Multi-slot page buffer gating prewarmed bitmap lookup before fallback to hotGroup.

### lib/EpdFont/SdCardFont.cpp
lines: 1558   read: full
- see lib/EpdFont/SdCardFont.h
- [LOCAL-LOOP] SdCardFont::readHeader::attempt (line 697-715) — retry loop driving SD font header reads up to 3 attempts.

### lib/EpdFont/SdCardFont.h
lines: 261   read: full
- [LATCH] SdCardFont::loaded_ (line 235) — states: false → true. Set at SdCardFont.cpp:729 (load), cleared at SdCardFont.cpp:186 (freeAll). Gates advance lookups, prewarming, and glyph extraction.
- [LATCH] SdCardFont::PerStyle::ligaturesLoaded (line 154) — states: false → true. Set at SdCardFont.cpp:322, cleared in freeAll(). Gates lazy loading of font ligature tables.
- [LATCH] SdCardFont::PerStyle::kernBlockIndexReady (line 156) — states: false → true. Set at SdCardFont.cpp:446, cleared in freeAll(). Gates lazy loading and indexing of kerning block offset table.

### lib/EpdFont/SdCardFontManager.cpp
lines: 100   read: full
- see lib/EpdFont/SdCardFontManager.h

### lib/EpdFont/SdCardFontManager.h
lines: 50   read: full
- [NULLABLE] SdCardFontManager::loadedFamilyName_, loaded_ (line 47, 49) — states: empty → populated. Set at SdCardFontManager.cpp:73/95 (loadFamily), cleared at SdCardFontManager.cpp:92 (clear). Gates fast font ID lookup for active font family.

### lib/EpdFont/SdCardFontRegistry.cpp
lines: 307   read: full
- see lib/EpdFont/SdCardFontRegistry.h

### lib/EpdFont/SdCardFontRegistry.h
lines: 68   read: full
- [ONE-WAY] SdCardFontRegistry::families_ (line 46) — states: empty → populated. Populated by discoverFonts() at boot/mount. Gates font family discovery and lookup by name.

### lib/Epub/Epub.cpp
lines: 1163   read: full
- see lib/Epub/Epub.h
- [LOCAL-LOOP] Epub::parseCssFiles::skippedRecoverableCssFile, sawPartial, sawError (line 398-400) — driving loop over multiple CSS files; determines whether partial or complete CSS cache is written to SD.

### lib/Epub/Epub.h
lines: 99   read: full
- [NULLABLE] Epub::bookMetadataCache (line 28) — states: nullptr → allocated → reset. Created in readMetadata(), freed during CSS parsing and section building to conserve heap. Gates spine, TOC, and metadata lookups.

### lib/Epub/Epub/BookCacheEntries.h
lines: 36   read: full
- none

### lib/Epub/Epub/BookMetadataCache.cpp
lines: 694   read: full
- see lib/Epub/Epub/BookMetadataCache.h

### lib/Epub/Epub/BookMetadataCache.h
lines: 162   read: full
- [LATCH] BookMetadataCache::loaded (line 75) — states: false → true. Set at BookMetadataCache.cpp:202/252 when cache read finishes, cleared at line 140 (clear). Gates reading spine and TOC metadata.
- [LATCH] BookMetadataCache::buildMode (line 76) — states: false → true. Set at BookMetadataCache.cpp:33 when starting cache build, cleared at line 204 (finalize). Gates writing entries and serializing to disk.
- [NULLABLE] BookMetadataCache::passOut (line 97) — states: nullptr → allocated → closed. Initialized at BookMetadataCache.cpp:44 for streaming disk writes, finalized and reset at line 203. Gates buffered writer mailbox for TOC serialization.

### lib/Epub/Epub/CacheLoadStatus.h
lines: 14   read: full
- [LATCH] cacheload::g_outOfMemoryFlag (line 11) — states: false → true. Declared via functions beginLoad(), markOutOfMemory(), wasOutOfMemory(); defined in lib/Epub/Epub/Page.cpp.

### lib/Epub/Epub/FootnoteEntry.h
lines: 16   read: full
- none

### lib/Epub/Epub/FootnoteVectorGrowth.h
lines: 45   read: full
- none

### lib/Epub/Epub/Page.cpp
lines: 499   read: full
- [LATCH] cacheload::g_outOfMemoryFlag (line 12, 36-38) — states: false → true. Cleared at L36 (beginLoad), set at L37 (markOutOfMemory). Read at Section.cpp:648 to gate whether cache failure deletes corrupted cache on SD or retains it.

### lib/Epub/Epub/Page.h
lines: 179   read: full
- none

### lib/Epub/Epub/ParsedText.cpp
lines: 1544   read: full
- see lib/Epub/Epub/ParsedText.h
- [LOCAL-LOOP] ParsedText::addWord::inWordSegment, isFirstSegment (line 671, 673) — drives focus-reading segmentation across hyphenated or punctuated tokens.

### lib/Epub/Epub/ParsedText.h
lines: 110   read: full
- [ONE-WAY] ParsedText::heapTruncated (line 21) — states: false → true. Set at ParsedText.cpp:463 when word allocation fails due to low heap, never cleared for the instance. Gates section cache generation (prevents saving incomplete layouts).
- [LATCH] ParsedText::heapTruncationTallyCount (ParsedText.cpp line 30) — states: 0 → N. Cleared in resetHeapTruncationTally(), incremented at ParsedText.cpp:464. Read by Section.cpp:470 to determine whether to persist or refuse built section.

### lib/Epub/Epub/ReaderFontScale.h
lines: 100   read: full
- none

### lib/Epub/Epub/Section.cpp
lines: 1045   read: full
- see lib/Epub/Epub/Section.h
- [LOCAL-LOOP] Section::createSectionFile::attempt, success (line 330, 331) — retry loop driving section file creation on SD up to 3 attempts.

### lib/Epub/Epub/Section.h
lines: 77   read: full
- [LATCH] Section::fileOpenForReading (line 24) — states: false → true. Set at Section.cpp:286 (openSectionFile), cleared at Section.cpp:141/216. Gates persistent open HalFile handle across page reads.

### lib/Epub/Epub/SectionCachePolicy.h
lines: 22   read: full
- none

### lib/Epub/Epub/StoredEpubCache.cpp
lines: 291   read: full
- none

### lib/Epub/Epub/StoredEpubCache.h
lines: 11   read: full
- none

### lib/Epub/Epub/VisibleTextOffsetLut.h
lines: 27   read: full
- none

### lib/Epub/Epub/VisibleTextUtils.h
lines: 22   read: full
- none

### lib/Epub/Epub/WordVectorGrowth.h
lines: 74   read: full
- none

### lib/Epub/Epub/blocks/Block.h
lines: 15   read: full
- none

### lib/Epub/Epub/blocks/BlockStyle.h
lines: 207   read: full
- none

### lib/Epub/Epub/blocks/ImageBlock.cpp
lines: 278   read: full
- [LATCH] failedImageHashes, failedImageCount (line 29, 30) — states: empty (0) → entries recorded. Appended at line 51 on decode failure. Gates skipping future rendering attempts of corrupt images in the current session.

### lib/Epub/Epub/blocks/ImageBlock.h
lines: 35   read: full
- none

### lib/Epub/Epub/blocks/ImageBlockSerialization.cpp
lines: 35   read: full
- none

### lib/Epub/Epub/blocks/TextBlock.cpp
lines: 294   read: full
- none

### lib/Epub/Epub/blocks/TextBlock.h
lines: 54   read: full
- none

### lib/Epub/Epub/converters/DirectPixelWriter.h
lines: 231   read: full
- none

### lib/Epub/Epub/converters/DitherUtils.h
lines: 27   read: full
- none

### lib/Epub/Epub/converters/GifRaster.cpp
lines: 429   read: full
- see lib/Epub/Epub/converters/GifRaster.h
- [PARSER] gifraster::Decoder::bitBuf, bitCount, blockPos, blockLen, codeSize, nextCode, oldCode, pass, emitted (line 17-43, 111-245) — states: streaming LZW bitstream and sub-block reader. Driven per pixel in nextByte(); gates LZW dictionary expansion and interlaced pass stepping.

### lib/Epub/Epub/converters/GifRaster.h
lines: 81   read: full
- [PARSER] gifraster::Decoder (line 42) — streaming GIF raster decoder state (bit buffer, LZW table, sub-block parser). See lib/Epub/Epub/converters/GifRaster.cpp.

### lib/Epub/Epub/converters/GifToFramebufferConverter.cpp
lines: 222   read: full
- [EDGE] GifRender::lastDstY (line 30) — states: -1 → destination row Y. Set at line 144. Gates suppression of duplicate destination row blits during vertical scaling.
- [LATCH] GifRender::caching (line 25) — states: false → true. Initialized at line 187, cleared at line 133 on write error. Gates streaming rendered rows into PixelCache.

### lib/Epub/Epub/converters/GifToFramebufferConverter.h
lines: 23   read: full
- none

### lib/Epub/Epub/converters/ImageDecoderFactory.cpp
lines: 114   read: full
- see lib/Epub/Epub/converters/ImageDecoderFactory.h

### lib/Epub/Epub/converters/ImageDecoderFactory.h
lines: 28   read: full
- [NULLABLE] ImageDecoderFactory::jpegDecoder, pngDecoder, gifDecoder (line 19, 21, 23) — states: nullptr → instantiated. Lazy singleton instances allocated on first format use, preserved across calls. Gates decoder allocation reuse.

### lib/Epub/Epub/converters/ImageDimsProbe.cpp
lines: 254   read: full
- see lib/Epub/Epub/converters/ImageDimsProbe.h
- [LOCAL-LOOP] imagedims::probeFromFile::attempt (line 243) — retry loop driving image dimension probe reads from SD up to 3 attempts.

### lib/Epub/Epub/converters/ImageDimsProbe.h
lines: 95   read: full
- [EXPLICIT] ImageDimsProbe::State (line 49) — states: START → HEADER → READING → FOUND → FAIL. Advanced by feed() in ImageDimsProbe.cpp; gates streaming parsing of PNG/JPEG/GIF headers.

### lib/Epub/Epub/converters/ImageMagic.h
lines: 31   read: full
- none

### lib/Epub/Epub/converters/ImageToFramebufferDecoder.cpp
lines: 26   read: full
- none

### lib/Epub/Epub/converters/ImageToFramebufferDecoder.h
lines: 40   read: full
- none

### lib/Epub/Epub/converters/JpegToFramebufferConverter.cpp
lines: 548   read: full
- [LATCH] JpegContext::caching (line 48) — states: false → true. Initialized at line 462, cleared at line 198 on write error. Gates streaming decoded scanlines to PixelCache on SD vs direct framebuffer blit.

### lib/Epub/Epub/converters/JpegToFramebufferConverter.h
lines: 21   read: full
- none

### lib/Epub/Epub/converters/PixelCache.h
lines: 188   read: full
- [LATCH] PixelCache::ok (line 42) — states: false → true. Set at line 59 (init), cleared at line 81/157 on SD write error. Gates incremental disk flushing and final cache retention.
- [TOKEN] PixelCache::bandStart (line 40) — states: 0 → Y offset. Advanced at line 100 in advanceTo(). Tracks streaming band window position on disk.

### lib/Epub/Epub/converters/PngLineConversion.h
lines: 168   read: full
- none

### lib/Epub/Epub/converters/PngRowExpansion.h
lines: 87   read: full
- none

### lib/Epub/Epub/converters/PngToFramebufferConverter.cpp
lines: 414   read: full
- [EDGE] PngContext::lastDstY (line 38) — states: -1 → destination row Y. Set at line 143. Gates skipping duplicate rendered scanlines during vertical downscaling.
- [LATCH] PngContext::caching (line 41) — states: false → true. Initialized at line 370, cleared at line 133 on write error. Gates streaming rendered scanlines into PixelCache.

### lib/Epub/Epub/converters/PngToFramebufferConverter.h
lines: 16   read: full
- none

### lib/Epub/Epub/css/CssParser.cpp
lines: 1209   read: full
- see lib/Epub/Epub/css/CssParser.h
- [PARSER] CssParser::loadFromStream::inComment, maybeSlash, prevStar, inAtRule, atDepth, bodyDepth, skippingRule, selector (line 634-642) — states: comment scanning, @-rule nesting, block brace depth, selector buffer overflow. Driven character-by-character; gates rule tokenization, property extraction, and malformed block skipping.
- [LATCH] CssParser::loadFromStream::ruleGrowthStopped_ (line 622, CssParser.h line 180) — states: false → true. Set at line 532 on low heap check. Gates adding further rules and signals ParseResult::Partial.

### lib/Epub/Epub/css/CssParser.h
lines: 182   read: full
- [LATCH] CssParser::ruleGrowthStopped_ (line 180) — states: false → true. Set at CssParser.cpp:532 when heap is low. Gates rule insertion into map and determines return value of loadFromStream().

### lib/Epub/Epub/css/CssStyle.h
lines: 299   read: full
- none

### lib/Epub/Epub/htmlEntities.cpp
lines: 116   read: full
- none

### lib/Epub/Epub/htmlEntities.h
lines: 9   read: full
- none

### lib/Epub/Epub/hyphenation/HyphenationCommon.cpp
lines: 471   read: full
- [EDGE] collectCodepoints::prev (line 214) — states: previous codepoint value in stream. Read at L218-456 upon encountering combining diacritics (0x0300..0x0328) to compose into NFC scalar. Gates Unicode normalization replacement in place.

### lib/Epub/Epub/hyphenation/HyphenationCommon.h
lines: 26   read: full
- none

### lib/Epub/Epub/hyphenation/Hyphenator.cpp
lines: 275   read: full
- [NULLABLE] Hyphenator::cachedHyphenator_ (line 13) — states: nullptr → LanguageHyphenator pointer. Set at line 275 in setPreferredLanguage(). Gates language-specific hyphenation pattern queries across layout passes.

### lib/Epub/Epub/hyphenation/Hyphenator.h
lines: 42   read: full
- [NULLABLE] Hyphenator::cachedHyphenator_ (line 42) — states: nullptr (no language hyphenator) → non-null (active LanguageHyphenator). Set by Hyphenator::setPreferredLanguage() at Hyphenator.cpp:46. Gates whether language-specific Liang pattern hyphenation is attempted vs explicit/fallback-only hyphenation in breakOffsets.

### lib/Epub/Epub/hyphenation/LanguageHyphenator.h
lines: 23   read: full
- none

### lib/Epub/Epub/hyphenation/LanguageRegistry.cpp
lines: 63   read: full
- none

### lib/Epub/Epub/hyphenation/LanguageRegistry.h
lines: 26   read: full
- none

### lib/Epub/Epub/hyphenation/LiangHyphenation.cpp
lines: 419   read: full
- none

### lib/Epub/Epub/hyphenation/LiangHyphenation.h
lines: 38   read: full
- none

### lib/Epub/Epub/hyphenation/SerializedHyphenationTrie.h
lines: 11   read: full
- none

### lib/Epub/Epub/hyphenation/generated/hyph-de.trie.h
lines: 10872   read: GENERATED-DATA
- none

### lib/Epub/Epub/hyphenation/generated/hyph-en.trie.h
lines: 1435   read: GENERATED-DATA
- none

### lib/Epub/Epub/hyphenation/generated/hyph-es.trie.h
lines: 735   read: GENERATED-DATA
- none

### lib/Epub/Epub/hyphenation/generated/hyph-fi.trie.h
lines: 95   read: GENERATED-DATA
- none

### lib/Epub/Epub/hyphenation/generated/hyph-fr.trie.h
lines: 384   read: GENERATED-DATA
- none

### lib/Epub/Epub/hyphenation/generated/hyph-it.trie.h
lines: 98   read: GENERATED-DATA
- none

### lib/Epub/Epub/hyphenation/generated/hyph-pl.trie.h
lines: 987   read: GENERATED-DATA
- none

### lib/Epub/Epub/hyphenation/generated/hyph-pt.trie.h
lines: 83   read: GENERATED-DATA
- none

### lib/Epub/Epub/hyphenation/generated/hyph-ru.trie.h
lines: 1771   read: GENERATED-DATA
- none

### lib/Epub/Epub/hyphenation/generated/hyph-sv.trie.h
lines: 1491   read: GENERATED-DATA
- none

### lib/Epub/Epub/hyphenation/generated/hyph-uk.trie.h
lines: 1138   read: GENERATED-DATA
- none

### lib/Epub/Epub/parsers/ChapterHtmlSlimParser.cpp
lines: 2371   read: full
- [PARSER] see lib/Epub/Epub/parsers/ChapterHtmlSlimParser.h for member state machines.
- [LOCAL-LOOP] ChapterHtmlSlimParser::parseAndBuildPages done, parser (lines 2107, 2136-2170) — states: parsing chunks → trailing data after </html> or EOF → completed. XML buffer feed loop parsing fixed 1024-byte chunks and handling trailing post-html junk.
- [LOCAL-LOOP] ChapterHtmlSlimParser::emitBufferedTableAsFragments nextRowIndex, fragmentRows, fragmentHeight (lines 601-660) — states: packing rows → page full (emit PageTableFragment, flush page) → done. Multi-phase loop chunking table rows across page boundaries.

### lib/Epub/Epub/parsers/ChapterHtmlSlimParser.h
lines: 205   read: full
- [PARSER] ChapterHtmlSlimParser::depth, skipUntilDepth (lines 37, 38) — states: normal parsing (depth <= skipUntilDepth) → subtree skipping (depth > skipUntilDepth). Incremented on XML start tags, decremented on end tags; gates processing of <head>, display:none, and unsupported image subtrees.
- [PARSER] ChapterHtmlSlimParser::boldUntilDepth, italicUntilDepth, underlineUntilDepth, strikethroughUntilDepth (lines 39-42) — states: inactive (INT_MAX) → active tag depth. Set on entering formatting tags (b, i, u, s), cleared on exiting matching depth in endElement; gates font style bitmask applied in flushPartWordBuffer.
- [PARSER] ChapterHtmlSlimParser::partWordBuffer, partWordBufferIndex (lines 45-46) — states: empty (0) → accumulating characters → full/boundary (flushed). Filled in characterData, flushed at whitespace/element boundaries/max size; gates word token generation into currentTextBlock.
- [LATCH] ChapterHtmlSlimParser::nextWordContinues (line 47) — states: false → true. Set at inline element boundaries, non-breaking spaces, or buffer overflow; cleared on whitespace, block starts, or table cell finalization. Gates whether the next flushed word attaches directly to the previous word without inter-word spacing.
- [ONE-WAY] ChapterHtmlSlimParser::htmlEnded (line 50) — states: false → true. Set in endElement upon seeing </html>; gates ignoring trailing parse errors so malformed converter data does not abort chapter.
- [LATCH] ChapterHtmlSlimParser::emptyTextBlockAfterImage (line 51) — states: false → true. Set when an image is emitted leaving an empty text block, cleared in startNewTextBlock; gates whether closing block inset is spent directly on the page layout.
- [NULLABLE] ChapterHtmlSlimParser::currentTextBlock (line 52) — states: nullptr → active ParsedText → flushed/reset. Instantiated in startNewTextBlock, populated via addWord, drained to pages in makePages/addLineToPage; gates text line extraction and block style merging.
- [NULLABLE] ChapterHtmlSlimParser::currentPage, currentPageNextY (lines 53-54) — states: nullptr → active Page (cursor at currentPageNextY) → completed/flushed. Created on demand, advanced as elements/lines are added, moved to completePageFn upon viewport overflow; gates visual element layout and pagination.
- [PARSER] ChapterHtmlSlimParser::inlineStyleStack, currentCssStyle (lines 72, 74) — states: empty stack / default style → pushed nested styles → popped. Pushed in startElement for styled tags/spans, popped in endElement; drives updateEffectiveInlineStyle.
- [FLAGS] ChapterHtmlSlimParser::effectiveBold, effectiveItalic, effectiveUnderline, effectiveStrikethrough, effectiveDirectionDefined, effectiveDirection, effectiveSup, effectiveSub (lines 75-83) — states: computed bit/enum flags derived from currentCssStyle and inlineStyleStack. Updated in updateEffectiveInlineStyle; gates font style resolution and text direction.
- [PARSER] ChapterHtmlSlimParser::tableDepth, tableRowIndex, tableColIndex, currentTableCellIsHeader, currentTableCellColSpan, currentTableBuffer (lines 106-116) — states: outside table (tableDepth==0) → buffering table (tableDepth==1, accumulating rows/cells) → unsupported fallback / nested table. Gated in startElement/endElement; gates grid fragment generation vs fallback paragraph emission.
- [LATCH] ChapterHtmlSlimParser::listItemBulletOnly (line 113) — states: false → true. Set when <li> emits a bullet word, cleared on text attachment (flushPartWordBuffer) or block close; gates block reuse so nested block elements inside <li> remain on the bullet's line.
- [LATCH] ChapterHtmlSlimParser::pendingAnchorId (line 121) — states: empty → latched id string → flushed. Set in startElement on seeing id attribute, deferred and pushed to anchorData in flushPendingAnchor / emitHorizontalRule; gates anchor-to-page mapping and TOC page breaks.
- [LATCH] ChapterHtmlSlimParser::insideBody, nonVisibleTextDepth, syntheticCharacterData (lines 130-132) — states: outside body → inside body visible → inside non-visible tag (<style>, <script>). Updated on body/non-visible tag start/end; gates visible text offset indexing for sync positions.
- [LATCH] ChapterHtmlSlimParser::currentPageVisibleOffsetSet, currentPageVisibleOffset (lines 127-128) — states: false (unset) → true (offset latched). Cleared on page creation, latched on first visible content; gates recording the reading position offset for each page.
- [PARSER] ChapterHtmlSlimParser::insideFootnoteLink, footnoteLinkDepth, currentFootnote, currentFootnoteLinkTextLen, pendingFootnotes, footnotesTruncated (lines 135-140) — states: outside link → inside <a> link (accumulating label in characterData) → link closed (stored in pendingFootnotes). Gates footnote linking to words and page footer generation.
- [LATCH] ChapterHtmlSlimParser::pendingPageBreak (line 143) — states: false → true. Set from blockStyle.pageBreakAfter in makePages, consumed in applyPendingPageBreak; gates page break before the next text block.
- [LATCH] ChapterHtmlSlimParser::keepWithNextLines, linesOnCurrentBlockPage (lines 144-145) — states: 0 → line count of heading block. Set in makePages, checked in tryCarryHeadingLastLine; gates carrying orphaned heading lines to the next page.

### lib/Epub/Epub/parsers/ContainerParser.cpp
lines: 107   read: full
- [PARSER] see lib/Epub/Epub/parsers/ContainerParser.h for member state machines.
- [LOCAL-LOOP] ContainerParser::write currentBufferPos, remainingInBuffer, remainingSize (lines 30-52) — states: chunks remaining → last chunk (remainingSize == toRead) → completed. Feeds 1024-byte chunks to expat parser and tracks stream completion.

### lib/Epub/Epub/parsers/ContainerParser.h
lines: 34   read: full
- [EXPLICIT] ContainerParser::state (lines 10-14, 18) — states: START → IN_CONTAINER → IN_ROOTFILES. Set in startElement (L67, L72), restored in endElement (L99, L101); gates extracting rootfile fullPath for the OEBPS package.
- [PARSER] ContainerParser::elementDepth (line 19) — states: 0 .. 64. Incremented on XML startElement (L59), decremented on endElement (L105); gates depth overflow error and parser halt.
- [PARSER] ContainerParser::remainingSize (line 16) — states: totalXmlSize → 0. Decremented in write() as chunks are parsed; gates isFinal flag to XML_ParseBuffer.
- [NULLABLE] ContainerParser::parser (line 17) — states: nullptr → active XML_Parser → destroyed/null. Created in setup(), destroyed on error or dtor; gates write processing.

### lib/Epub/Epub/parsers/ContentOpfParser.cpp
lines: 432   read: full
- [PARSER] see lib/Epub/Epub/parsers/ContentOpfParser.h for member state machines.
- [LOCAL-LOOP] ContentOpfParser::write currentBufferPos, remainingInBuffer, remainingSize (lines 67-91) — states: chunks remaining → last chunk (remainingSize == toRead) → completed. Feeds 1024-byte chunks to expat parser and tracks stream completion.

### lib/Epub/Epub/parsers/ContentOpfParser.h
lines: 80   read: full
- [EXPLICIT] ContentOpfParser::state (lines 15-25, 31) — states: START → IN_PACKAGE → (IN_METADATA [IN_BOOK_TITLE | IN_BOOK_AUTHOR | IN_BOOK_LANGUAGE] | IN_MANIFEST | IN_SPINE | IN_GUIDE). Set in startElement (L107, L112, L120, L125, L130, L135, L143, L162), popped in endElement (L386-424); gates element and text routing for EPUB package parsing.
- [LATCH] ContentOpfParser::useItemIndex (line 44) — states: false → true. Set upon entering spine if itemIndex is non-empty; gates binary search vs linear SD file scan for itemref-to-href resolution.
- [LATCH] ContentOpfParser::coverItemId (line 35) — states: empty → parsed item id. Set in metadata `<meta name="cover">`, matched against manifest items; gates assigning coverItemHref for image media types.
- [PARSER] ContentOpfParser::elementDepth (line 33) — states: 0 .. 64. Incremented on XML startElement (L100), decremented on endElement (L430); gates max recursion depth abort.
- [PARSER] ContentOpfParser::remainingSize (line 29) — states: totalXmlSize → 0. Decremented in write() as chunks are parsed; gates isFinal flag to XML_ParseBuffer.
- [NULLABLE] ContentOpfParser::parser (line 30) — states: nullptr → active XML_Parser → destroyed/null. Created in setup(), destroyed on error or dtor; gates write processing.

### lib/Epub/Epub/parsers/FootnoteGuard.h
lines: 35   read: full
- none

### lib/Epub/Epub/parsers/GuideReference.h
lines: 44   read: full
- none

### lib/Epub/Epub/parsers/InlineStyleEntry.h
lines: 72   read: full
- none

### lib/Epub/Epub/parsers/TocNavParser.cpp
lines: 189   read: full
- [PARSER] see lib/Epub/Epub/parsers/TocNavParser.h for member state machines.
- [LOCAL-LOOP] TocNavParser::write currentBufferPos, remainingInBuffer, remainingSize (lines 33-57) — states: chunks remaining → last chunk (remainingSize == toRead) → completed. Feeds 1024-byte chunks to expat parser and tracks stream completion.

### lib/Epub/Epub/parsers/TocNavParser.h
lines: 52   read: full
- [EXPLICIT] TocNavParser::state (lines 13-21, 26) — states: START → IN_HTML → IN_BODY → IN_NAV_TOC → IN_OL → IN_LI → IN_ANCHOR. Set in startElement (L72, L77, L85, L100, L105, L112), popped in endElement (L160, L165, L172, L174, L180); gates extracting TOC labels and href targets from nav doc.
- [PARSER] TocNavParser::olDepth (line 34) — states: 0 .. N. Incremented on <ol> (L99), decremented on </ol> (L170); determines hierarchical TOC level and drives state transition back to IN_NAV_TOC or parent IN_LI.
- [PARSER] TocNavParser::currentLabel, currentHref (lines 36-37) — states: empty → accumulating → flushed to cache. Reset at <li> start, captured in <a> and characterData, committed to cache at </a>; gates TOC entry creation.
- [PARSER] TocNavParser::elementDepth (line 28) — states: 0 .. 64. Incremented on XML startElement (L64), decremented on endElement (L187); gates max recursion depth abort.
- [PARSER] TocNavParser::remainingSize (line 24) — states: totalXmlSize → 0. Decremented in write() as chunks are parsed; gates isFinal flag to XML_ParseBuffer.
- [NULLABLE] TocNavParser::parser (line 25) — states: nullptr → active XML_Parser → destroyed/null. Created in setup(), destroyed on error or dtor; gates write processing.

### lib/Epub/Epub/parsers/TocNcxParser.cpp
lines: 186   read: full
- [PARSER] see lib/Epub/Epub/parsers/TocNcxParser.h for member state machines.
- [LOCAL-LOOP] TocNcxParser::write currentBufferPos, remainingInBuffer, remainingSize (lines 33-57) — states: chunks remaining → last chunk (remainingSize == toRead) → completed. Feeds 1024-byte chunks to expat parser and tracks stream completion.

### lib/Epub/Epub/parsers/TocNcxParser.h
lines: 40   read: full
- [EXPLICIT] TocNcxParser::state (lines 11, 16) — states: START → IN_NCX → IN_NAV_MAP → IN_NAV_POINT → IN_NAV_LABEL → IN_NAV_LABEL_TEXT. Set in startElement (L85, L90, L96, L105, L110), popped in endElement (L140, L145, L153); gates extracting TOC labels and src targets from NCX navMap.
- [PARSER] TocNcxParser::currentDepth (line 25) — states: 0 .. N. Incremented on <navPoint> (L97), decremented on </navPoint> (L150); determines TOC hierarchy level and transitions back to IN_NAV_MAP at 0.
- [PARSER] TocNcxParser::currentLabel, currentSrc (lines 20-21) — states: empty → accumulating → flushed to cache. Cleared at <navPoint>, captured in <text> and <content>, emitted to cache at </content>; gates TOC entry emission.
- [PARSER] TocNcxParser::elementDepth (line 18) — states: 0 .. 64. Incremented on XML startElement (L78), decremented on endElement (L184); gates max recursion depth abort.
- [PARSER] TocNcxParser::remainingSize (line 14) — states: totalXmlSize → 0. Decremented in write() as chunks are parsed; gates isFinal flag to XML_ParseBuffer.
- [NULLABLE] TocNcxParser::parser (line 15) — states: nullptr → active XML_Parser → destroyed/null. Created in setup(), destroyed on error or dtor; gates write processing.

### lib/FsHelpers/FsHelpers.cpp
lines: 203   read: full
- none

### lib/FsHelpers/FsHelpers.h
lines: 78   read: full
- none

### lib/GfxRenderer/Bitmap.cpp
lines: 320   read: full
- [PARSER] see lib/GfxRenderer/Bitmap.h for member state machines.

### lib/GfxRenderer/Bitmap.h
lines: 103   read: full
- [EDGE] Bitmap::prevRowY (line 99) — states: -1 → 0 .. height-1. Incremented in readNextRow (Bitmap.cpp:210) across row reads; gates y-coordinate input to quantize() for ordered dither pattern.
- [NULLABLE] Bitmap::atkinsonDitherer, fsDitherer (lines 101, 102) — states: nullptr → allocated ditherer → deleted. Allocated in parseHeaders (Bitmap.cpp:188, 194) when highColor && dithering, stepped per row and reset in rewindToData; gates Atkinson vs Floyd-Steinberg pixel error diffusion.
- [SUSPECT] Bitmap::errorCurRow, errorNextRow (lines 97, 98) — deleted in Bitmap::~Bitmap (Bitmap.cpp:18, 19) but never assigned or written anywhere in Bitmap (grep confirmed; leftover from refactor into BitmapHelpers).

### lib/GfxRenderer/BitmapHelpers.cpp
lines: 149   read: full
- none

### lib/GfxRenderer/BitmapHelpers.h
lines: 302   read: full
- [EDGE] Atkinson1BitDitherer::errorRow0, errorRow1, errorRow2 (lines 100-102) — states: zeroed → accumulated errors. Circulated in nextRow (lines 83-89), cleared in reset; gates error addition and 1-bit quantization for current and subsequent rows.
- [EDGE] AtkinsonDitherer::errorRow0, errorRow1, errorRow2 (lines 186-188) — states: zeroed → accumulated errors. Circulated in nextRow (lines 169-175), cleared in reset; gates error addition and 2-bit quantization for current and subsequent rows.
- [EDGE] FloydSteinbergDitherer::rowCount (line 298) — states: 0 .. N. Incremented in nextRow (line 283), reset to 0 in reset; gates serpentine scan direction (left-to-right on even rows, right-to-left on odd rows).
- [EDGE] FloydSteinbergDitherer::errorCurRow, errorNextRow (lines 300, 301) — states: zeroed → accumulated errors. Swapped in nextRow (lines 278-280), cleared in reset; gates error propagation across adjacent scanlines.

### lib/GfxRenderer/FontCacheManager.cpp
lines: 206   read: full
- [PARSER] see lib/GfxRenderer/FontCacheManager.h for member state machines.

### lib/GfxRenderer/FontCacheManager.h
lines: 65   read: full
- [EXPLICIT] FontCacheManager::scanMode_ (lines 48, 49) — states: None → Scanning. Set to Scanning on PrewarmScope entry (FontCacheManager.cpp:151), reset to None in endScanAndPrewarm (L161); gates glyph recording via recordText.
- [PARSER] FontCacheManager::scanCodepointCount_, scanFontCount_, scanCodepoints_, scanGroupCounts_ (lines 59-63) — states: empty (0) → accumulating unique glyphs per font/style → flushed in endScanAndPrewarm. Cleared on scope start/end; gates batch cache prewarming prior to page rendering.
- [LATCH] FontCacheManager::scanOverflowWarned_ (line 64) — states: false → true. Set when scanCodepointCount_ reaches MAX_SCAN_CODEPOINTS (FontCacheManager.cpp:140), reset on new scope; gates duplicate warning log suppression.
- [NULLABLE] FontCacheManager::fontDecompressor_ (line 46) — states: nullptr → active FontDecompressor*. Set via setFontDecompressor; gates cache prewarming, stats logging, and cache clearing.
- [LATCH] FontCacheManager::PrewarmScope::active_ (line 39) — states: true → false (on move). Set in ctor, cleared on move-construction; gates destructor executing endScanAndPrewarm and clearCache.

### lib/GfxRenderer/GfxRenderer.cpp
lines: 2153   read: full
- [PARSER] see lib/GfxRenderer/GfxRenderer.h for member state machines.
- [TIMER] start_ms (line 1402) — states: 0 → timestamp set at clearScreen (L1405) and finishDisplayBuffer (L1482). Read at displayBufferAsync (L1459); gates elapsed render time log.
- [ONE-WAY] oobWarned (line 384) — states: false → true. Latched on first out-of-bounds physical coordinate in drawPixel; gates error log suppression for subsequent violations.
- [LOCAL-LOOP] GfxRenderer::wrappedText remaining, currentLine, lines (lines 1542-1606) — states: word consumption → line full (push line) → last line truncation → completed. Word-wrapping loop building wrapped lines under maxWidth and maxLines.
- [LOCAL-LOOP] GfxRenderer::truncatedText low, high, mid (lines 1519-1527) — states: binary search range [low, high]. Converges on maximum character prefix fitting maxWidth with ellipsis.

### lib/GfxRenderer/GfxRenderer.h
lines: 335   read: full
- [EXPLICIT] GfxRenderer::renderMode (lines 33, 47) — states: BW → GRAYSCALE_LSB → GRAYSCALE_MSB. Set via setRenderMode; gates glyph plane decoding in drawGlyphBitmap and 2bpp pixel filtering in drawBitmap.
- [EXPLICIT] GfxRenderer::orientation (lines 36-41, 48) — states: Portrait → LandscapeClockwise → PortraitInverted → LandscapeCounterClockwise. Set via setOrientation; gates coordinate rotation (rotateCoordinates), screen dimensions, and rectangular fill orientations.
- [NULLABLE] GfxRenderer::frameBuffer (line 52) — states: allocated pointer → nullptr (lent to build phase) → restored. Cleared in releaseFrameBufferForBuild (GfxRenderer.cpp:122), restored in restoreFrameBufferAfterBuild (L136); gates all drawing, clearing, and screen refresh operations.
- [LATCH] GfxRenderer::FrameBufferLoan::active_ (line 304) — states: false → true. Set in ctor when framebuffer loan succeeds, cleared in end(); gates RAII restoration of framebuffer after build.
- [LATCH] GfxRenderer::_stripActive, _stripBuf, _stripY0, _stripRows (lines 77-80) — states: inactive (false) → active (true). Set in beginStripTarget (GfxRenderer.cpp:1989), cleared in endStripTarget (L1993); gates redirecting drawPixel, fillRectImpl, and clearScreen to strip scratch band.
- [LATCH] GfxRenderer::bwBufferChunks (line 57) — states: empty/null chunks → allocated backup chunks → restored/freed. Allocated in storeBwBuffer (GfxRenderer.cpp:2055), restored and freed in restoreBwBuffer (L2105); gates preserving BW screen across full-frame grayscale passes.
- [LATCH] GfxRenderer::darkMode (line 50) — states: false ↔ true. Set via setDarkMode; gates screen inversion before displayBufferAsync and restoration in finishDisplayBuffer.
- [NULLABLE] GfxRenderer::fontCacheManager_ (line 68) — states: nullptr → active FontCacheManager*. Set via setFontCacheManager; gates delegation of font prewarming and scan-mode recording in drawText.

### lib/GfxRenderer/GlyphBitmap.h
lines: 119   read: full
- none

### lib/Html/HtmlSection.cpp
lines: 300   read: full
- [PARSER] see lib/Html/HtmlSection.h for member state machines.

### lib/Html/HtmlSection.h
lines: 48   read: full
- [LATCH] HtmlSection::fileOpenForReading (line 40) — states: false → true. Set in loadPageFromSectionFile (HtmlSection.cpp:256), cleared in closeSectionFile (L38); gates reusing open section file handle across sequential page reads.
- [NULLABLE] HtmlSection::file (line 39) — states: closed → open for read/write → closed. Managed across loadSectionFile, createSectionFile, and closeSectionFile.
- [EDGE] HtmlSection::currentPage (line 31) — states: 0 .. pageCount-1. Caller-set page index read in loadPageFromSectionFile; gates seeking to LUT offset and deserializing requested page.

### lib/HttpHeader/HttpHeader.cpp
lines: 94   read: full
- none

### lib/HttpHeader/HttpHeader.h
lines: 13   read: full
- none

### lib/HttpOrigin/HttpOrigin.h
lines: 79   read: full
- none

### lib/I18n/I18n.cpp
lines: 63   read: full
- [PARSER] see lib/I18n/I18n.h for member state machines.
- [ONE-WAY] I18n::getInstance::instance (line 11) — states: uninitialized → initialized singleton. Created on first access; gates access to i18n translation system.

### lib/I18n/I18n.h
lines: 44   read: full
- [EXPLICIT] I18n::_language (lines 23, 24, 39) — states: Language::EN .. Language::VI. Set via setLanguage; gates string catalog offset table selection in get().

### lib/I18n/I18nKeys.h
lines: 949   read: GENERATED-DATA
- none

### lib/ImageConverter/ImageConverter.cpp
lines: 64   read: full
- none

### lib/ImageConverter/ImageConverter.h
lines: 21   read: full
- none

### lib/InflateReader/InflateReader.cpp
lines: 155   read: full
- [PARSER] see lib/InflateReader/InflateReader.h for member state machines.
- [NULLABLE] g_sharedWindow (line 20) — states: nullptr → allocated 32KB window → freed. Allocated in ensureSharedWindow or init (L44, L89), freed in releaseSharedWindow; shared decompressor dictionary buffer.
- [LATCH] g_sharedWindowInUse (line 21) — states: false ↔ true. Set when an InflateReader claims g_sharedWindow (L51), cleared in deinit (L104); gates fallback to private malloc on concurrent/re-entrant inflate.

### lib/InflateReader/InflateReader.h
lines: 109   read: full
- [PARSER] InflateReader::decomp (line 106) — states: initialized via uzlib_uncompress_init → streaming chunks via uzlib_uncompress → TINF_DONE or error. Internal uzlib state machine tracking bitstream, huffman tables, and sliding window positions.
- [NULLABLE] InflateReader::ringBuffer (line 107) — states: nullptr (one-shot mode) → 32KB window pointer (streaming mode) → nullptr. Set in init, freed or unreferenced in deinit; gates 32KB sliding window back-reference capability.
- [LATCH] InflateReader::usesSharedWindow (line 108) — states: false ↔ true. Set in init (InflateReader.cpp:50), cleared in deinit (L110); gates releasing g_sharedWindowInUse vs calling free(ringBuffer).

### lib/JpegToBmpConverter/JpegToBmpConverter.cpp
lines: 787   read: full
- [NULLABLE] s_jpegFile (line 174) — states: nullptr → active HalFile* → caller-owned. Set in jpegFileToBmpStreamInternal (L533); file handle for JPEGDEC callbacks.
- [PARSER] BmpConvertCtx::mcuBuf (line 221) — states: empty → accumulating MCU block columns → full MCU row (flushed to scaling/dithering). Cleared per MCU row; gates full-width scanline processing.
- [PARSER] BmpConvertCtx::currentOutY, nextOutY_srcStart, rowAccum, rowCount (lines 224-227) — states: 0 → accumulating weighted source rows → flushed via flushScaledRow. Gates area-averaged vertical downscaling.
- [EDGE] BmpConvertCtx::smoothNextOutY, smoothPrevY, smoothPrevRow, smoothCurrRow (lines 229-234) — states: uninitialized (-1) → holding previous row and blending with current row → finishSmoothUpscale. Gates bilinear row interpolation for progressive covers.
- [LATCH] BmpConvertCtx::error (line 242) — states: false → true. Set on invalid block geometry or smoothing error; aborts subsequent callback processing.
- [LOCAL-LOOP] bmpDrawCallback blockX, validW, y (lines 428-478) — states: accumulating columns → row boundary reached → flush output rows. Coordinates decoding chunks into BMP scanlines.
- [LOCAL-LOOP] isProgressiveJpeg file markers (lines 491-516) — states: scanning markers → SOF2 found (progressive true) or baseline marker found (false) or EOF.

### lib/JpegToBmpConverter/JpegToBmpConverter.h
lines: 20   read: full
- none

### lib/JsonParser/ReleaseJsonParser.cpp
lines: 265   read: full
- [PARSER] see lib/JsonParser/ReleaseJsonParser.h for member state machines.

### lib/JsonParser/ReleaseJsonParser.h
lines: 80   read: full
- [EXPLICIT] ReleaseJsonParser::position (lines 30-34, 61) — states: TOP_LEVEL → IN_ASSETS_ARRAY → IN_ASSET_OBJECT. Transitioned on object/array start/end; gates key routing and asset parsing scope.
- [EXPLICIT] ReleaseJsonParser::lastKey (lines 36-45, 62) — states: NONE → TAG_NAME | RELEASE_NAME | ASSETS | ASSET_NAME | ASSET_URL | ASSET_SIZE | ASSET_DIGEST. Set in sOnKey, cleared upon consuming value in sOnString/sOnNumber/etc.; gates field assignment.
- [PARSER] ReleaseJsonParser::depth, assetDepth (lines 63, 64) — states: 0 .. N. Incremented on nested containers, decremented on close; assetDepth reaching 0 triggers commitAsset and transitions position back to IN_ASSETS_ARRAY.
- [ONE-WAY] ReleaseJsonParser::tagFound (line 73) — states: false → true. Set when tag_name string is captured (ReleaseJsonParser.cpp:144); gates foundTag query.
- [ONE-WAY] ReleaseJsonParser::firmwareFound (line 74) — states: false → true. Set in commitAsset (ReleaseJsonParser.cpp:92) when matching firmware filename is identified; gates foundFirmware query.
- [PARSER] ReleaseJsonParser::currentAssetName, currentAssetUrl, currentAssetDigest, currentAssetSize (lines 76-79) — states: empty/0 → accumulating fields → committed or discarded. Reset at asset object start and commitAsset; gates copying matching asset to firmware fields.

### lib/JsonParser/StreamingJsonParser.cpp
lines: 249   read: full
- [PARSER] see lib/JsonParser/StreamingJsonParser.h for member state machines.
- [LOCAL-LOOP] StreamingJsonParser::feed i, c, state (lines 19-41) — states: character-by-character feed across SCANNING, string, number, literal, or skip states until buffer end or error.

### lib/JsonParser/StreamingJsonParser.h
lines: 73   read: full
- [EXPLICIT] StreamingJsonParser::state (lines 32-39, 61) — states: SCANNING → IN_STRING_KEY | IN_STRING_VALUE | IN_NUMBER | IN_LITERAL | SKIP_STRING. Transitioned on token boundaries ('"', ':', numbers, literals); gates character accumulation and SAX callback dispatch.
- [LATCH] StreamingJsonParser::expectingValue (line 62) — states: false ↔ true. Set on ':' delimiter (StreamingJsonParser.cpp:85), cleared on commas/containers/value ends; gates whether next string token is a key or a value.
- [LATCH] StreamingJsonParser::escaped (line 63) — states: false ↔ true. Set on backslash inside string, cleared on next char; gates escape character translation.
- [LATCH] StreamingJsonParser::tokenOverflow (line 64) — states: false → true. Set when token exceeds TOKEN_BUF_SIZE - 1; gates suppressing callbacks for truncated tokens.
- [LATCH] StreamingJsonParser::error (line 65) — states: false → true. Set on nesting depth overflow (>32) or literal mismatch; gates halting feed loop.
- [PARSER] StreamingJsonParser::nestingStack, nestingDepth (lines 67, 68) — states: empty (0) .. 32 elements (OBJECT / ARRAY). Pushed on '{' / '[', popped on '}' / ']'; gates inArray() determination for unkeyed values.
- [PARSER] StreamingJsonParser::literalExpected, literalLen, literalPos (lines 70-72) — states: matching literal string index 1 .. literalLen. Progressed in handleLiteral; gates emitting onBool / onNull on match completion.

### lib/KOReaderSync/ChapterXPathResolver.cpp
lines: 685   read: full
- [LATCH] ParagraphTextCounter::insideBody, nonVisibleDepth (lines 211, 215) — states: outside body → inside body → non-visible subtree. Set in onStartElement, cleared in onEndElement; gates visible character accumulation.
- [PARSER] XPathParagraphResolver::paragraphCount, depth, path (lines 340-344) — states: 0 .. targetParagraph. Incremented on <p> elements; halts parser and constructs XPath on reaching targetParagraph.
- [LATCH] XPathParagraphResolver::stopped (line 339) — states: false → true. Set when target paragraph matched; halts expat parser via XML_StopParser.
- [LATCH] XPathProgressResolver::pendingTextNode (line 565) — states: true ↔ false. Set on markup boundaries (elements, comments, PI, CDATA), cleared on consuming characterData; gates incrementing text()[N] node index counter.
- [LATCH] XPathProgressResolver::insideBody, nonVisibleDepth (lines 563, 568) — states: outside body → inside body → non-visible subtree. Gates characterData offset matching and XPath resolution.
- [LATCH] XPathProgressResolver::stopped (line 564) — states: false → true. Set when target character offset is resolved; halts expat parser.

### lib/KOReaderSync/ChapterXPathResolver.h
lines: 49   read: full
- none

### lib/KOReaderSync/CrossPointPosition.h
lines: 18   read: full
- none

### lib/KOReaderSync/KOReaderCredentialStore.cpp
lines: 126   read: full
- [PARSER] see lib/KOReaderSync/KOReaderCredentialStore.h for member state machines.
- [ONE-WAY] KOReaderCredentialStore::instance (line 12) — states: static singleton instance initialized at program start.

### lib/KOReaderSync/KOReaderCredentialStore.h
lines: 85   read: full
- [EXPLICIT] KOReaderCredentialStore::matchMethod (lines 9-12, 36) — states: FILENAME ↔ BINARY. Set via setMatchMethod; gates KOReader document ID calculation strategy.
- [TOKEN] KOReaderCredentialStore::activeProfile (line 35) — states: 0 .. 3. Set via setActiveProfileIndex; selects active profile within profiles array.

### lib/KOReaderSync/KOReaderDocumentId.cpp
lines: 97   read: full
- none

### lib/KOReaderSync/KOReaderDocumentId.h
lines: 45   read: full
- none

### lib/KOReaderSync/KOReaderJsonIO.cpp
lines: 138   read: full
- none

### lib/KOReaderSync/KOReaderJsonIO.h
lines: 8   read: full
- none

### lib/KOReaderSync/KOReaderPendingProgress.cpp
lines: 121   read: full
- [PARSER] see lib/KOReaderSync/KOReaderPendingProgress.h for member state machines.
- [HANDSHAKE] kosync_pending::queueMutex (line 17) — states: unlocked ↔ locked. Mutex synchronizing reading loop (queue) and background network task (pushAll) access to pending progress file.
- [LOCAL-LOOP] kosync_pending::pushAll record, outcome, pushed (lines 91-115) — states: pushing record → outcome (Pushed/Rejected → remove record, KeepTryNext → keep and advance, KeepStop → keep and break) → finished. Multi-phase push loop over queued reading positions.

### lib/KOReaderSync/KOReaderPendingProgress.h
lines: 93   read: full
- [EXPLICIT] kosync_pending::PushOutcome (lines 52-57) — states: Pushed → Rejected → KeepTryNext → KeepStop. Resolved in classifyPush; gates record removal vs retry and loop termination in pushAll.
- [TIMER] kosync_pending::attemptDue (lines 78-82) — states: not attempted (!attempted) → attempted (waiting kRetryGapMs: 60s) → due. Gates background sync retry throttling.

### lib/KOReaderSync/KOReaderProgressPolicy.h
lines: 14   read: full
- none

### lib/KOReaderSync/KOReaderSyncClient.cpp
lines: 407   read: full
- [PARSER] see lib/KOReaderSync/KOReaderSyncClient.h for class error and code definitions.
- [TOKEN] KOReaderSyncClient::lastHttpCode (line 16) — values: 0 ↔ HTTP status code (e.g. 200, 201, 204, 401, 404, etc.). Set after each HTTP transaction (lines 229, 268, 371); reset to 0 at the start of sync operations (lines 208, 246, 330). Inspected via getLastHttpCode().
- [LOCAL-LOOP] performKoSyncWithRedirects hop, status, guard (lines 159-170) — states: hop (0 .. kMaxRedirects = 5) → perform request → redirect status check → followKoSyncRedirect (evaluates HTTP origin change and drops/re-applies credentials) → repeat or return status/ESP_ERR_HTTP_MAX_REDIRECT.
- [LATCH] ResponseBuffer::overflowed (lines 45, 52) — states: false → true. Latches true when HTTP response body exceeds MAX_RESPONSE_BYTES (16KB); checked in authenticate/getProgress/updateProgress to return SERVER_ERROR.

### lib/KOReaderSync/KOReaderSyncClient.h
lines: 123   read: full
- [EXPLICIT] KOReaderSyncClient::Error (lines 23-32) — states: OK → NO_CREDENTIALS → NETWORK_ERROR → AUTH_FAILED → SERVER_ERROR → JSON_ERROR → NOT_FOUND → LOW_MEMORY. Client outcome status codes returned across all sync API operations.
- [TOKEN] KOReaderSyncClient::lastHttpCode (lines 87-88) — values: 0 or HTTP response code from the most recent network call. Accessible via getLastHttpCode().

### lib/KOReaderSync/ProgressComparison.cpp
lines: 51   read: full
- none

### lib/KOReaderSync/ProgressComparison.h
lines: 15   read: full
- [EXPLICIT] ProgressComparison (line 7) — states: LocalAhead, Synchronized, RemoteAhead, Unknown. 4-way ordering enum between local reading position and remote sync position.
- [EXPLICIT] RemoteRecordChoice (line 9) — states: Primary, Alternate. Selection enum between primary and alternate remote reading records.

### lib/KOReaderSync/ProgressMapper.cpp
lines: 895   read: full
- [EXPLICIT] ParagraphStreamer::tagState (lines 221, 537-565) — states: TAG_IDLE → TAG_IN_NAME → TAG_ATTRS → TAG_IDLE. Lexical streaming state machine for HTML tag names and attributes.
- [EXPLICIT] ParagraphStreamer::attrState (lines 233-240, 291-374) — states: ATTR_FIND_NAME → ATTR_READ_NAME → ATTR_AFTER_NAME → ATTR_BEFORE_VALUE → ATTR_CAPTURE_D / ATTR_CAPTURE_S. Lexical attribute parser scanning for anchor `id` attribute values.
- [PARSER] ParagraphStreamer HTML ancestry & text node tracker (lines 187-586) — states: htmlDepth (0 .. N), nonVisibleDepth (0 .. N for head/style/script/title), matchedDepth (0 .. stepCount), siblingCounters[MAX_XPATH_DEPTH], insideStep[MAX_XPATH_DEPTH], stepEnteredAtDepth[MAX_XPATH_DEPTH], currentTextNode (1 .. N), targetTextNode. Tracks multi-level DOM hierarchy and matches KOReader XPath steps to locate exact target codepoint offset.
- [LATCH] ParagraphStreamer::revPFound & revDone (lines 196-197, 378-390, 420-428, 470-478) — states: revPFound (false → true when XPath ancestry or legacy paragraph is matched; resets false if container closes prematurely), revDone (false → true when target visible codepoint count revChar is reached, capturing targetVisChars).
- [LATCH] ParagraphStreamer::globalInTag & globalInEntity (lines 189-190, 603-661) — states: globalInTag (false ↔ true on '<' and '>'), globalInEntity (false ↔ true on '&' and ';'/delimiter/overflow). Directs bytes between entity resolution, tag processing, and visible codepoint counting.
- [LATCH] ParagraphStreamer::inAttrQuote (lines 243-244, 568-584) — states: false ↔ true on attribute quote delimiter ('"' or '\''). Prevents '/' within attribute strings from falsely triggering XML self-closing tag handling.

### lib/KOReaderSync/ProgressMapper.h
lines: 54   read: full
- none

### lib/Logging/Logging.cpp
lines: 181   read: full
- [LATCH] developerLogWriteInProgress (line 34) — states: clear (0) → set (1). Set at L54 via test_and_set, cleared at L61. Gating reentrant logging calls from FreeRTOS tasks during storage operations.
- [ONE-WAY] rtcLogMagic (line 29) — states: uninitialized (!= 0xDEADBEEF) → valid (0xDEADBEEF). Set at L71, L180. Gates whether RTC log ring buffer is trusted or cleared.

### lib/Logging/Logging.h
lines: 143   read: full
- none

### lib/Lua/lapi.h
lines: 48   read: full
- none

### lib/Lua/lauxlib.h
lines: 253   read: full
- [NULLABLE] luaL_Stream::closef, f (lines 205, 206) — states: incompletely created (f == NULL) → open (f != NULL, closef != NULL) → closed (closef == NULL). Gating stream operations and closing.

### lib/Lua/lcode.h
lines: 103   read: full
- none

### lib/Lua/lctype.h
lines: 89   read: full
- none

### lib/Lua/ldebug.h
lines: 48   read: full
- none

### lib/Lua/ldo.h
lines: 75   read: full
- none

### lib/Lua/lfunc.h
lines: 50   read: full
- none

### lib/Lua/lgc.h
lines: 182   read: full
- none

### lib/Lua/ljumptab.h
lines: 43   read: full
- none

### lib/Lua/llex.h
lines: 111   read: full
- [PARSER] LexState::current, t, lookahead (lines 88, 91, 92) — streaming lexer state machine tracking current char and lookahead token; gates token progression during Lua parsing.

### lib/Lua/llimits.h
lines: 361   read: full
- none

### lib/Lua/lmem.h
lines: 74   read: full
- none

### lib/Lua/lobject.h
lines: 799   read: full
- [FLAGS] GCObject::marked (line 263) — states: white0/white1/gray/black and generational age (G_NEW..G_OLD). Gates GC mark/sweep traversal and generational barrier transitions.
- [HYBRID] UpVal::v.p, u (lines 625, 628) — states: open (v.p points to stack, u.open active) → closed (v.p points to &u.value, u.value active). Gates upvalue access during closure lifecycle.

### lib/Lua/lopcodes.h
lines: 374   read: full
- none

### lib/Lua/lopnames.h
lines: 26   read: full
- none

### lib/Lua/lparser.h
lines: 158   read: full
- [EXPLICIT] expdesc::k (line 66) — states: VVOID..VVARARG. Determines code generation strategy for expressions.
- [LATCH] FuncState::needclose (line 152) — states: 0 (no close needed) → 1 (needs close). Set during block/upvalue compilation; gates generation of OP_CLOSE / OP_RETURN closing upvalues.
- [PARSER] FuncState::bl, freereg, nactvar (lines 138, 148, 150) — compiler block and register allocation context; tracks current scope depth, active locals, and next available register.

### lib/Lua/lprefix.h
lines: 42   read: full
- none

### lib/Lua/lstate.h
lines: 377   read: full
- [EXPLICIT] global_State::gcstate (line 245) — states: GCSpropagate(0) → GCSenteratomic(1) → GCSatomic(2) → GCSswpallgc(3) → GCSswpfinobj(4) → GCSswptobefnz(5) → GCSswpend(6) → GCScallfin(7) → GCSpause(8). Drives incremental GC stepping.
- [EXPLICIT] global_State::gckind (line 246) — states: KGC_INC(0) vs KGC_GEN(1). Selects GC collector mode (incremental vs generational).
- [FLAGS] global_State::gcstp (line 250) — states: running (0) vs stopped bitmask (GCSTPUSR | GCSTPGC | GCSTPCLS). Gates whether garbage collector runs.
- [ONE-WAY] global_State::nilvalue (line 242) — states: uninitialized (!nil) → initialized (nil). Checked via completestate(g); gates whether global state initialization is complete.
- [FLAGS] CallInfo::callstatus (line 188) — states: bitflags (CIST_C, CIST_FRESH, CIST_HOOKED, CIST_YPCALL, CIST_TAIL, CIST_HOOKYIELD, CIST_FIN, CIST_TRAN, CIST_CLSRET, CIST_RECST). Tracks call frame status and execution mode.
- [EXPLICIT] lua_State::status (line 289) — states: LUA_OK(0), LUA_YIELD(1), LUA_ERRRUN(2), LUA_ERRSYNTAX(3), LUA_ERRMEM(4), LUA_ERRERR(5). Gates thread execution and coroutine resume.
- [FLAGS] lua_State::nCcalls (line 305) — states: lower 16 bits C stack depth, upper 16 bits non-yieldable call counter. Gates yieldable(L).
- [TIMER] lua_State::hookcount, basehookcount (lines 307, 308) — countdown counter decremented on each instruction until 0, triggering debug count hook; reloaded via resethookcount(L).

### lib/Lua/lstring.h
lines: 50   read: full
- none

### lib/Lua/ltable.h
lines: 51   read: full
- none

### lib/Lua/ltm.h
lines: 85   read: full
- none

### lib/Lua/lua.h
lines: 473   read: full
- none

### lib/Lua/luaconf.h
lines: 743   read: full
- none

### lib/Lua/lualib.h
lines: 47   read: full
- none

### lib/Lua/lundump.h
lines: 33   read: full
- none

### lib/Lua/lvm.h
lines: 115   read: full
- none

### lib/Lua/lzio.h
lines: 54   read: full
- [PARSER] Zio::n, p (lines 45, 46) — buffered stream state machine tracking remaining bytes in buffer and buffer pointer; refills via luaZ_fill when n reaches 0.


### lib/Markdown/Markdown.cpp
lines: 1034   read: full
- [LATCH] knownBadParseFailures (line 35) — states: empty → cached bad versions. Map in anonymous namespace caching files that failed parse for a given file size and timestamp to prevent repeat parse failures.
- [LATCH] HtmlOutput::ok (line 82) — states: true → false. Tracks failure during callback-driven HTML conversion.

### lib/Markdown/Markdown.h
lines: 59   read: full
- [LATCH] Markdown::EmbedBudget::rejected (line 43) — states: false → true. Latches true when embedding budget is exceeded.
- [ONE-WAY] Markdown::loaded (line 50) — states: false → true. Set true when Markdown document AST is loaded.
- [NULLABLE] Markdown::ast (line 53) — states: nullptr → valid AST root pointer. Holds the parsed Markdown abstract syntax tree.
- [NULLABLE] Markdown::navigation (line 54) — states: nullptr → valid navigation pointer. Holds the cached navigation structure.

### lib/Markdown/MarkdownAST.h
lines: 348   read: full
- [EXPLICIT] MdNode::type (line 122) — states: MdNodeType enum (None, Document, Paragraph, Heading, Blockquote, List, ListItem, CodeBlock, ThematicBreak, HtmlBlock, Table, TableRow, TableCell, FootnoteDefinition, MathBlock, TaskItem, Text, Emphasis, Strong, Code, Link, Image, HtmlInline, LineBreak, SoftBreak, Strikethrough, FootnoteReference, MathInline). Determines node semantics in the Markdown AST.
- [FLAGS] MdListItemDetail::isTask (line 87) — states: false / true. Indicates whether list item represents a task item.
- [FLAGS] MdListItemDetail::taskChecked (line 88) — states: false / true. Indicates whether task item is checked.

### lib/Markdown/MarkdownLimits.h
lines: 35   read: full
- none

### lib/Markdown/MarkdownNavigation.cpp
lines: 261   read: full
- see lib/Markdown/MarkdownNavigation.h

### lib/Markdown/MarkdownNavigation.h
lines: 81   read: full
- [LATCH] MarkdownNavigation::depthLimitExceeded (line 70) — states: false → true. Latches true if heading hierarchy traversal exceeds maximum nesting depth.

### lib/Markdown/MarkdownOptional.h
lines: 23   read: full
- [NULLABLE] MdOptional<T>::hasValue (line 21) — states: false (empty/uninitialized) ↔ true (value present). Indicates presence of optional AST node value.

### lib/Markdown/MarkdownParser.cpp
lines: 713   read: full
- see lib/Markdown/MarkdownParser.h

### lib/Markdown/MarkdownParser.h
lines: 63   read: full
- [NULLABLE] MarkdownParser::root (line 29) — states: nullptr → allocated root AST node. Root container for parsed Markdown document.
- [PARSER] MarkdownParser::nodeStack (line 30) — states: empty ↔ open container nodes. Nesting stack for document, list, blockquote, and paragraph nodes during parsing.
- [LATCH] MarkdownParser::limitExceeded (line 32) — states: false → true. Latches true when node count or nesting depth limits are exceeded.

### lib/Markdown/MarkdownPreprocessor.cpp
lines: 807   read: full
- [LOCAL-LOOP] [PARSER] inFence, fence (lines 740, 741) — states: outside fence ↔ inside code fence. Tracks fenced code block boundaries across lines.
- [LOCAL-LOOP] [PARSER] inCode, codeFence (lines 163, 164) — states: outside inline code ↔ inside backtick fence. Tracks inline code segments during line tokenization.

### lib/Markdown/MarkdownPreprocessor.h
lines: 51   read: full
- none

### lib/Markdown/MarkdownRenderer.cpp
lines: 1209   read: full
- see lib/Markdown/MarkdownRenderer.h

### lib/Markdown/MarkdownRenderer.h
lines: 121   read: full
- [NULLABLE] MarkdownRenderer::currentPage (line 54) — states: nullptr ↔ active page node pointer. Points to the currently active page being rendered.
- [NULLABLE] MarkdownRenderer::currentTextBlock (line 55) — states: nullptr ↔ active text block node pointer. Points to the current text block being accumulated.
- [LATCH] MarkdownRenderer::depthLimitExceeded (line 59) — states: false → true. Latched true if AST rendering recursion depth exceeds limit.
- [FLAGS] MarkdownRenderer::isBold (line 62) — states: false ↔ true. Inline rendering style flag for bold text.
- [FLAGS] MarkdownRenderer::isItalic (line 63) — states: false ↔ true. Inline rendering style flag for italic text.
- [FLAGS] MarkdownRenderer::isPreformatted (line 64) — states: false ↔ true. Inline rendering style flag for preformatted/code text.
- [PARSER] MarkdownRenderer::listDepth (line 65) — states: 0 ↔ nesting level. Tracks list nesting depth for indentation.
- [PARSER] MarkdownRenderer::blockquoteDepth (line 66) — states: 0 ↔ nesting level. Tracks blockquote nesting depth for border/margins.
- [EDGE] MarkdownRenderer::lastProgress (line 72) — states: -1 ↔ 0..100. Tracks last reported rendering progress percentage to suppress redundant callbacks.

### lib/Markdown/MarkdownSection.cpp
lines: 274   read: full
- see lib/Markdown/MarkdownSection.h

### lib/Markdown/MarkdownSection.h
lines: 54   read: full
- [TOKEN] MarkdownSection::currentPage (line 37) — states: 0 ↔ totalPages - 1. Current section page index.
- [LATCH] MarkdownSection::fileOpenForReading (line 45) — states: false ↔ true. Tracks whether underlying file descriptor is open for reading.

### lib/Memory/BuildScratch.cpp
lines: 51   read: full
- [NULLABLE] buildscratch::block (line 9) — states: nullptr ↔ allocated scratch buffer. Pointer to shared temporary scratch memory block.
- [LATCH] buildscratch::claimed (line 13) — states: false ↔ true. Mutual exclusion latch for claiming the shared scratch block.

### lib/Memory/BuildScratch.h
lines: 27   read: full
- none

### lib/Memory/HeapGuard.cpp
lines: 81   read: full
- none

### lib/Memory/HeapGuard.h
lines: 79   read: full
- none

### lib/Memory/HeapTrace.cpp
lines: 61   read: full
- [LATCH] heaptrace::markCount (line 16) — states: 0 ↔ N. Counter tracking active heap trace markers.

### lib/Memory/HeapTrace.h
lines: 55   read: full
- none

### lib/Memory/Memory.h
lines: 73   read: full
- none

### lib/MiniBidi/BidiUtils.cpp
lines: 255   read: full
- [NULLABLE] bidiLineScratch (line 78) — states: nullptr ↔ heap-allocated uint32_t scratch buffer. Static scratch buffer reused for BiDi line processing.

### lib/MiniBidi/BidiUtils.h
lines: 32   read: full
- none

### lib/MiniBidi/minibidi.h
lines: 162   read: full
- none

### lib/OpdsParser/OpdsParser.cpp
lines: 288   read: full
- see lib/OpdsParser/OpdsParser.h

### lib/OpdsParser/OpdsParser.h
lines: 130   read: full
- [NULLABLE] OpdsParser::parser (line 103) — states: nullptr ↔ XML_Parser instance. Handle to expat XML parser.
- [PARSER] OpdsParser::inEntry (line 109) — states: false ↔ true. Expat XML parse state tracking entry element.
- [PARSER] OpdsParser::inTitle (line 110) — states: false ↔ true. Expat XML parse state tracking title element.
- [PARSER] OpdsParser::inAuthor (line 111) — states: false ↔ true. Expat XML parse state tracking author element.
- [PARSER] OpdsParser::inAuthorName (line 112) — states: false ↔ true. Expat XML parse state tracking author name element.
- [PARSER] OpdsParser::inId (line 113) — states: false ↔ true. Expat XML parse state tracking entry id element.
- [LATCH] OpdsParser::collectCurrentEntry (line 114) — states: false ↔ true. Latches true when currently parsed entry matches target criteria.
- [ONE-WAY] OpdsParser::errorOccured (line 128) — states: false → true. Latches true on unrecoverable XML parsing error.
- [ONE-WAY] OpdsParser::feedTruncated (line 129) — states: false → true. Latches true when feed input stream was truncated.

### lib/OpdsParser/OpdsStream.cpp
lines: 15   read: full
- none

### lib/OpdsParser/OpdsStream.h
lines: 23   read: full
- none

### lib/OpdsParser/OpenSearchParser.cpp
lines: 72   read: full
- [ONE-WAY] OpenSearchState::foundAtom (line 15) — states: false → true. Latches true when atom OpenSearch link template is found during XML parsing.

### lib/OpdsParser/OpenSearchParser.h
lines: 30   read: full
- none

### lib/PngToBmpConverter/PngToBmpConverter.cpp
lines: 907   read: full
- [ONE-WAY] PngDecodeContext::idatFinished (line 196) — states: false → true. Latches true when PNG IDAT chunk sequence completes.
- [LOCAL-LOOP] currentOutY, nextOutY_srcStart, rowAccum, rowCount (lines 673-676, 809-866) — states: row-by-row accumulator loop state during vertical downsampling and dithering passes.

### lib/PngToBmpConverter/PngToBmpConverter.h
lines: 17   read: full
- none

### lib/SdWebPlugin/SdWebPluginPolicy.cpp
lines: 227   read: full
- none

### lib/SdWebPlugin/SdWebPluginPolicy.h
lines: 76   read: full
- none

### lib/Serialization/ObfuscationUtils.cpp
lines: 93   read: full
- none

### lib/Serialization/ObfuscationUtils.h
lines: 32   read: full
- none

### lib/Serialization/Serialization.h
lines: 235   read: full
- [PARSER] serialization::BufferedReader::fill_ (line 81) — states: 0 ↔ buffer size. Number of valid bytes in read buffer.
- [PARSER] serialization::BufferedReader::pos_ (line 82) — states: 0 ↔ fill_. Current read offset in buffer.
- [PARSER] serialization::BufferedWriter::fill_ (line 146) — states: 0 ↔ buffer size. Current write accumulation offset in buffer.
- [LATCH] serialization::BufferedWriter::failed_ (line 147) — states: false → true. Latches true when write or flush operation encounters I/O failure.

### lib/Txt/Txt.cpp
lines: 188   read: full
- see lib/Txt/Txt.h

### lib/Txt/Txt.h
lines: 34   read: full
- [ONE-WAY] Txt::loaded (line 12) — states: false → true. Set true when text file is successfully opened and indexed.

### lib/Utf8/Utf8.cpp
lines: 212   read: full
- [LOCAL-LOOP] [PARSER] haveBase, base (lines 65, 66) — states: false/true, codepoint. Accumulator state in utf8ComposeNfc loop tracking base character for combining accents.
- [LOCAL-LOOP] [PARSER] base, baseStart (lines 94, 95) — states: codepoint, offset. In-place NFC composition cursor state tracking current base character and position.

### lib/Utf8/Utf8.h
lines: 105   read: full
- none

### lib/Utf8/Utf8ComposeTable.h
lines: 229   read: full
- none

### lib/XmlParserUtils/XmlParserUtils.h
lines: 23   read: full
- none

### lib/Xtc/Xtc.cpp
lines: 723   read: full
- see lib/Xtc/Xtc.h

### lib/Xtc/Xtc.h
lines: 114   read: full
- [NULLABLE] Xtc::parser (line 28) — states: nullptr ↔ allocated XtcParser instance. Pointer to underlying XTC file parser.
- [ONE-WAY] Xtc::loaded (line 29) — states: false → true. Set true upon successful file load.

### lib/Xtc/Xtc/XtcParser.cpp
lines: 553   read: full
- see lib/Xtc/Xtc/XtcParser.h

### lib/Xtc/Xtc/XtcParser.h
lines: 114   read: full
- [LATCH] xtc::XtcParser::m_isOpen (line 89) — states: false ↔ true. Indicates whether XTC file is opened for reading.
- [FLAGS] xtc::XtcParser::m_hasChapters (line 97) — states: false / true. Header flag indicating presence of chapter table.
- [ONE-WAY] xtc::XtcParser::m_chaptersLoaded (line 98) — states: false → true. Set true upon lazy loading of chapter metadata.
- [EDGE] xtc::XtcParser::m_lastError (line 99) — states: XtcError enum. Records last error condition encountered during parsing or page extraction.

### lib/Xtc/Xtc/XtcTypes.h
lines: 153   read: full
- none

### lib/ZipFile/StoredShadow.cpp
lines: 143   read: full
- none

### lib/ZipFile/StoredShadow.h
lines: 22   read: full
- none

### lib/ZipFile/StoredZipWriter.cpp
lines: 543   read: full
- see lib/ZipFile/ZipFile.h

### lib/ZipFile/ZipFile.cpp
lines: 638   read: full
- see lib/ZipFile/ZipFile.h
- [LOCAL-LOOP] ZipFile::loadFileStatSlim::wrapped (line 155) — states: false → true. Set at L169 when entry not found starting from last cursor startPos; causes loop to wrap around to centralDirOffset and terminates scan if wrapped and entryStart >= startPos (L163). Gates central directory search wrap-around.
- [LATCH] ScopedOpenClose::needsClose, ok (line 59, 60) — states: false ↔ true. Set in constructor (L45-46); on destruction calls zf.close() if needsClose and ok (L49). Gates automatic RAII closure of opened archive file.
- [PARSER] ZipInflateCtx::fileRemaining (line 13) — states: compressedSize → 0. Decremented in zipReadCallback (L78) as bytes are read from disk. Gates decompressor EOF signal when 0 (L65).

### lib/ZipFile/ZipFile.h
lines: 160   read: full
- [EXPLICIT] ZipKind (line 10) — enum class: StoredOnly, HasDeflate, Unsupported, Corrupt. Used in ZipInspect (L13).
- [LATCH] ZipFile::ZipDetails::isSet, zipDetails (line 41, 64) — states: false → true. Initialized false; set true in loadZipDetails() (ZipFile.cpp:294). Gates parsing EOCD record and central directory offsets from disk.
- [LATCH] ZipFile::lastCentralDirPosValid, lastCentralDirPos (line 68, 69) — states: invalid → valid. Set in loadAllFileStatSlims() (ZipFile.cpp:133) and loadFileStatSlim() (ZipFile.cpp:193); cleared in close() (ZipFile.cpp:313). Gates starting search offset in central directory.
- [NULLABLE] ZipFile::file (line 63) — states: closed → open. Set in open() (ZipFile.cpp:301), cleared in close() (ZipFile.cpp:310). Gates archive file availability via isOpen().

### lib/hal/HalClock.cpp
lines: 182   read: full
- see lib/hal/HalClock.h
- [LOCAL-LOOP] HalClock::syncFromNTP::i (line 165) — states: 0 .. 50 (loop count). Polled every 100ms waiting for sntp_get_sync_status() == SNTP_SYNC_STATUS_COMPLETED. Gates synchronous NTP acquisition timeout.

### lib/hal/HalClock.h
lines: 48   read: full
- [ONE-WAY] HalClock::_available (line 12) — states: false → true. Initialized false; set in begin() (HalClock.cpp:42) after successful I2C probe to DS3231. Gates RTC access in isAvailable(), getTime(), and syncFromNTP().
- [TIMER] HalClock::_lastPollMs, _cachedHour, _cachedMinute, _hasCachedTime (line 13-16) — states: empty → cached. _lastPollMs set in getTime() (HalClock.cpp:95), cleared to 0 in writeTimeToRTC() (HalClock.cpp:145). Gates skipping I2C reads if elapsed time < CLOCK_POLL_MS (10s), returning cached time.

### lib/hal/HalDisplay.cpp
lines: 125   read: full
- see lib/hal/HalDisplay.h

### lib/hal/HalDisplay.h
lines: 89   read: full
- [EXPLICIT] HalDisplay::RefreshMode (line 14) — enum: FULL_REFRESH, HALF_REFRESH, FAST_REFRESH. Converted to EInkDisplay::RefreshMode for panel refresh calls.

### lib/hal/HalGPIO.cpp
lines: 365   read: full
- see lib/hal/HalGPIO.h
- [LOCAL-LOOP] HalGPIO::verifyPowerButtonWakeup (line 316-320) — loops checking BTN_POWER hold duration against calibratedDuration; falls back to startDeepSleep() if released early.

### lib/hal/HalGPIO.h
lines: 133   read: full
- [EXPLICIT] HalGPIO::DeviceType (line 68) — enum class: X4, X3.
- [EXPLICIT] HalGPIO::WakeupReason (line 121) — enum class: PowerButton, AfterFlash, AfterUSBPower, TimerRefresh, Other.
- [ONE-WAY] HalGPIO::_deviceType (line 71) — states: X4 → X3. Set in begin() (HalGPIO.cpp:197) via detectDeviceTypeWithFingerprint(). Gates pin configurations and device-specific hardware behavior.
- [EDGE] HalGPIO::lastUsbConnected, usbStateChanged (line 64, 65) — states: false ↔ true. Updated in update() (HalGPIO.cpp:208-209). Gates wasUsbStateChanged() notifications.
- [FLAGS] HalGPIO::virtualButtons (line 129) — VirtualButtonState<BUTTON_COUNT> containing activeMask, pressedMask, releasedMask, heldTime (see lib/hal/VirtualButtonState.h).

### lib/hal/HalPowerManager.cpp
lines: 259   read: full
- see lib/hal/HalPowerManager.h
- [LATCH] HalPowerManager::Lock::valid, held (line 52, 53) — states: false ↔ true. Acquired in constructor (L215-221), released in destructor (L235-254). Gates incrementing and decrementing HalPowerManager::lockCount.

### lib/hal/HalPowerManager.h
lines: 65   read: full
- [FLAGS] HalPowerManager::isLowPower (line 19) — states: false ↔ true. Set true in setPowerSaving() when scaling to LOW_POWER_FREQ (HalPowerManager.cpp:93), cleared when restoring normalFreq (HalPowerManager.cpp:102). Gates CPU frequency switching.
- [TOKEN] HalPowerManager::lockCount (line 21) — states: 0 .. N. Incremented by Lock constructor (HalPowerManager.cpp:220), decremented by Lock destructor (HalPowerManager.cpp:242). Gates whether CPU frequency can scale down to low power (only when lockCount == 0).
- [ONE-WAY] HalPowerManager::_batteryUseI2C (line 24) — states: false → true. Set in begin() (HalPowerManager.cpp:47) if deviceIsX3(). Gates choosing I2C fuel gauge vs ADC sampling.
- [TIMER] HalPowerManager::_batteryCachedPercent, _batteryLastPollMs (line 25, 26) — states: 0 .. 100 / timestamp. Updated in getBatteryPercentage() (HalPowerManager.cpp:181, 195). Gates throttling battery polling to BATTERY_POLL_MS (1500ms).

### lib/hal/HalStorage.cpp
lines: 268   read: full
- see lib/hal/HalStorage.h
- [LATCH] HalStorage::StorageLock::held_ (line 83) — states: false ↔ true. Set in constructor (L63), cleared in destructor (L78). Gates mutex release on destruction.

### lib/hal/HalStorage.h
lines: 109   read: full
- [SUSPECT] HalStorage::initialized (line 60) — declared in lib/hal/HalStorage.h:60, never read or written anywhere in repo (grep confirmed).
- [NULLABLE] HalFile::impl (line 69) — states: nullptr ↔ valid Impl. Initialized in constructors, reset in destructor/move assignment under StorageLock. Gates isOpen() and operator bool().

### lib/hal/HalSystem.cpp
lines: 230   read: full
- see lib/hal/HalSystem.h
- [LATCH] HalSystem::pendingPanicReport (line 77) — states: empty ↔ populated string. Set in begin() (HalSystem.cpp:104), read in checkPanic() (HalSystem.cpp:110), cleared in clearPanic() (HalSystem.cpp:138). Gates crash dump generation to /crash_report.txt.
- [NULLABLE] settingsProvider (line 15) — function pointer callback, set in setSettingsProvider() (HalSystem.cpp:17), read in getPanicInfo() (HalSystem.cpp:156). Gates appending settings snapshot to panic report.
- [FLAGS] panicMessage, panicStack (line 19, 20) — RTC_NOINIT_ATTR arrays surviving warm boots. Set in panic handlers (__wrap_panic_abort, __wrap_panic_print_backtrace), cleared in clearPanic() (HalSystem.cpp:134-137) and begin() on normal reset.

### lib/hal/HalSystem.h
lines: 29   read: full
- [EXPLICIT] HalSystem::ResetClass (line 12) — enum class: Normal, Panic, InterruptWdt, TaskWdt, OtherWdt, Brownout.

### lib/hal/VirtualButtonState.h
lines: 79   read: full
- [FLAGS] VirtualButtonState::activeMask, pressedMask, releasedMask (line 75-77) — states: bitmasks 0x00 .. 0xFF. Bits set in inject() (line 38-41), cleared in drain() (line 64-66). Gates isPressed(), wasPressed(), wasReleased(), hasPressed(), hasReleased().
- [TIMER] VirtualButtonState::heldTime (line 78) — states: 0 .. heldTimeMs. Set in inject() (line 42), cleared in drain() (line 67). Gates getHeldTime() for simulated duration.

### open-x4-sdk/libs/display/EInkDisplay/include/EInkDisplay.h
lines: 186   read: full
- [EXPLICIT] EInkDisplay::RefreshMode (line 14) — enum: FULL_REFRESH, HALF_REFRESH, FAST_REFRESH.
- [EXPLICIT] EInkDisplay::GrayPlane (line 21) — enum: GRAY_PLANE_LSB, GRAY_PLANE_MSB.
- [ONE-WAY] EInkDisplay::_x3Mode (line 147) — states: false → true. Set in setDisplayX3() (EInkDisplay.cpp:219). Gates X3-specific controller protocols, SPI speed, LUTs, and power sequences.
- [LATCH] EInkDisplay::_x3RedRamSynced (line 148) — states: false ↔ true. Set false in begin() and displayGrayBuffer(); set true in cleanupGrayscaleBuffers() (L722) and displayBufferAsync() (L889). Gates differential refresh vs full sync on X3.
- [TOKEN] EInkDisplay::_x3InitialFullSyncsRemaining (line 154) — states: 2 → 1 → 0. Initialized to 2 on X3 in begin() (L255), decremented on full sync (L892). Gates forcing first two paints on X3 to full sync.
- [LATCH] EInkDisplay::_x3ForceFullSyncNext, _x3ForcedConditionPassesNext (line 155, 156) — states: false ↔ true. Set in requestResync() (L223-224), cleared at L894-895. Gates promoting next X3 paint to full sync.
- [SUSPECT] EInkDisplay::_x3GrayState.lastBaseWasPartial (line 150) — written at EInkDisplay.cpp:786, no reader anywhere in repo (grep confirmed).
- [LATCH] EInkDisplay::_x3GrayState.lsbValid (line 151) — states: false ↔ true. Set true in copyGrayscaleLsbBuffers() (L643), cleared in copyGrayscaleLsbBuffers(null) (L623) and displayGrayBuffer() (L1101). Gates copyGrayscaleMsbBuffers() and displayGrayBuffer() on X3.
- [SUSPECT] EInkDisplay::drawGrayscale (line 172) — written to false at EInkDisplay.cpp:1030, 1105, never set to true, no reader anywhere in repo (grep confirmed).
- [LATCH] EInkDisplay::isScreenOn (line 169) — states: false ↔ true. Set true when powering up analog rails/clock (L820, 877, 1083, 1158), set false when powering off/sleeping (L437, 833, 1092, 1164, 1238). Gates sending power-on commands vs keeping rails on.
- [LATCH] EInkDisplay::customLutActive (line 170) — states: false ↔ true. Set in setCustomLUT() (L1213, 1216). Gates displayMode bitmask in refreshDisplayAsync() (L1176).
- [LATCH] EInkDisplay::inGrayscaleMode (line 171) — states: false ↔ true. Set true in displayGrayBuffer() (L1106), set false on revert (L613, 741, 975, 1031). Gates calling grayscaleRevert() before standard monochrome refresh.
- [NULLABLE] EInkDisplay::frameBuffer, frameBufferActive (line 159, 162) — pointers toggled in swapBuffers() (L602) for double buffering.

### open-x4-sdk/libs/display/EInkDisplay/src/EInkDisplay.cpp
lines: 1335   read: full
- see open-x4-sdk/libs/display/EInkDisplay/include/EInkDisplay.h
- [LOCAL-LOOP] EInkDisplay::waitForRefresh (line 321-332) — states: wait-busy-high → sawLow → wait-busy-low (on X3). Loops polling digitalRead(_busy) until transition completes or 30s timeout. Gates panel controller ready.
- [LOCAL-LOOP] EInkDisplay::waitWhileBusy (line 373-384) — states: wait-busy-high → sawLow → wait-busy-low (on X3). Loops polling digitalRead(_busy) until transition completes or 30s timeout. Gates panel controller ready.

### open-x4-sdk/libs/hardware/BatteryMonitor/include/BatteryMonitor.h
lines: 24   read: full
- none

### open-x4-sdk/libs/hardware/BatteryMonitor/src/BatteryMonitor.cpp
lines: 53   read: full
- none

### open-x4-sdk/libs/hardware/InputManager/include/InputManager.h
lines: 117   read: full
- [EDGE] InputManager::currentState, lastState (line 99, 100) — states: bitmasks 0 .. 0x7F. Updated in update() (InputManager.cpp:87, 106). Gates debouncing and calculating edge event masks.
- [LATCH] InputManager::pressedEvents, releasedEvents (line 101, 102) — states: 0 .. 0x7F. Calculated in update() (InputManager.cpp:93-94) after DEBOUNCE_DELAY, cleared at start of update() (L81-82). Gates wasPressed(), wasAnyPressed(), wasReleased(), peekReleased(), wasAnyReleased().
- [TIMER] InputManager::lastDebounceTime (line 103) — timestamp updated on raw state change (InputManager.cpp:86). Gates state latching when elapsed > DEBOUNCE_DELAY (5ms).
- [TIMER] InputManager::buttonPressStart, buttonPressFinish (line 104, 105) — timestamps recorded on press start and release finish (InputManager.cpp:98, 103). Gates getHeldTime().

### open-x4-sdk/libs/hardware/InputManager/src/InputManager.cpp
lines: 153   read: full
- see open-x4-sdk/libs/hardware/InputManager/include/InputManager.h

### open-x4-sdk/libs/hardware/SDCardManager/include/SDCardManager.h
lines: 53   read: full
- [LATCH] SDCardManager::initialized (line 49) — states: false ↔ true. Set in begin() (SDCardManager.cpp:15, 23, 27). Gates ready(), freeBytes(), listFiles(), readFile(), writeFile(), ensureDirectoryExists().

### open-x4-sdk/libs/hardware/SDCardManager/src/SDCardManager.cpp
lines: 321   read: full
- see open-x4-sdk/libs/hardware/SDCardManager/include/SDCardManager.h

### src/BookmarkStore.cpp
lines: 371   read: full
- see src/BookmarkStore.h

### src/BookmarkStore.h
lines: 84   read: full
- [EXPLICIT] BookmarkStore::AddResult (line 27) — enum class: Added, LimitReached.
- [LATCH] BookmarkStore::dirty (line 78) — states: false ↔ true. Set true in addBookmark() (BookmarkStore.cpp:84), removeBookmarkForPage() (L101), removeBookmarkAt() (L108); cleared in loadForBook() (L31), unload() (L56), saveToFile() (L128, 131), clearAll() (L143). Gates saving changes to SD card in saveToFile().
- [NULLABLE] BookmarkStore::bookFilePath, storeFilePath (line 74, 77) — states: empty ↔ set. Set in loadForBook(), cleared in unload(). Gates file operations for active book.

### src/BuiltinFonts.cpp
lines: 230   read: full
- none

### src/BuiltinFonts.h
lines: 22   read: full
- none

### src/CrossPointSettings.cpp
lines: 875   read: full
- see src/CrossPointSettings.h

### src/CrossPointSettings.h
lines: 558   read: full
- [EXPLICIT] CrossPointSettings::SLEEP_SCREEN_MODE (line 26) — enum: DARK, LIGHT, CUSTOM, TRANSPARENT, FOLLOW_THEME, SMART, ROMAN_CLOCK_SLEEP, etc.
- [EXPLICIT] CrossPointSettings::SLEEP_SCREEN_COVER_MODE (line 48) — enum: FIT, CROP.
- [EXPLICIT] CrossPointSettings::SLEEP_SCREEN_COVER_FILTER (line 49) — enum: NO_FILTER, BLACK_AND_WHITE, INVERTED_BLACK_AND_WHITE.
- [EXPLICIT] CrossPointSettings::SLEEP_SCREEN_SOURCE (line 55) — enum: SLEEP_SOURCE_SLEEP, SLEEP_SOURCE_POKEDEX, SLEEP_SOURCE_ALL.
- [EXPLICIT] CrossPointSettings::SLEEP_CYCLE_MODE (line 61) — enum: SLEEP_CYCLE_RANDOM, SLEEP_CYCLE_SEQUENTIAL.
- [EXPLICIT] CrossPointSettings::SLEEP_SCREEN_SPLIT (line 62) — enum: SLEEP_SPLIT_UNIFIED, SLEEP_SPLIT_SMART.
- [EXPLICIT] CrossPointSettings::TIMED_SLEEP_REFRESH_MODE (line 63) — enum: TIMED_REFRESH_OFF, TIMED_REFRESH_1H, TIMED_REFRESH_2H, TIMED_REFRESH_4H, TIMED_REFRESH_8H, TIMED_REFRESH_24H, TIMED_REFRESH_SCREENSAVER.
- [EXPLICIT] CrossPointSettings::STATUS_BAR_MODE (line 77) — enum: NONE, NO_PROGRESS, FULL, BOOK_PROGRESS_BAR, ONLY_BOOK_PROGRESS_BAR, CHAPTER_PROGRESS_BAR.
- [EXPLICIT] CrossPointSettings::STATUS_BAR_PROGRESS_BAR (line 86) — enum: BOOK_PROGRESS, CHAPTER_PROGRESS, HIDE_PROGRESS.
- [EXPLICIT] CrossPointSettings::STATUS_BAR_PROGRESS_BAR_THICKNESS (line 92) — enum: PROGRESS_BAR_THIN, PROGRESS_BAR_NORMAL, PROGRESS_BAR_THICK.
- [EXPLICIT] CrossPointSettings::STATUS_BAR_TITLE (line 98) — enum: BOOK_TITLE, CHAPTER_TITLE, HIDE_TITLE.
- [EXPLICIT] CrossPointSettings::STATUS_BAR_CLOCK_MODE (line 100) — enum: STATUS_BAR_CLOCK_HIDE, STATUS_BAR_CLOCK_RIGHT, STATUS_BAR_CLOCK_LEFT.
- [EXPLICIT] CrossPointSettings::ORIENTATION (line 102) — enum: PORTRAIT, LANDSCAPE_CW, INVERTED, LANDSCAPE_CCW.
- [EXPLICIT] CrossPointSettings::FRONT_BUTTON_LAYOUT (line 113) — enum: BACK_CONFIRM_LEFT_RIGHT, LEFT_RIGHT_BACK_CONFIRM, LEFT_BACK_CONFIRM_RIGHT, BACK_CONFIRM_RIGHT_LEFT, LEFT_LEFT_RIGHT_RIGHT.
- [EXPLICIT] CrossPointSettings::FRONT_BUTTON_HARDWARE (line 123) — enum: FRONT_HW_BACK, FRONT_HW_CONFIRM, FRONT_HW_LEFT, FRONT_HW_RIGHT.
- [EXPLICIT] CrossPointSettings::SIDE_BUTTON_LAYOUT (line 134) — enum: PREV_NEXT, NEXT_PREV, SIDE_BUTTONS_DISABLED, NEXT_NEXT.
- [EXPLICIT] CrossPointSettings::FRONT_BUTTON_ORIENTATION_AWARE (line 142) — enum: FRONT_ORIENTATION_AWARE_OFF, FRONT_ORIENTATION_AWARE_NAV_BUTTONS, FRONT_ORIENTATION_AWARE_ALL_BUTTONS.
- [EXPLICIT] CrossPointSettings::SIDE_LONG_PRESS (line 150) — enum: SIDE_LONG_CHAPTER_SKIP, SIDE_LONG_FONT_SIZE, SIDE_LONG_OFF.
- [EXPLICIT] CrossPointSettings::FONT_FAMILY (line 159) — enum: BOOKERLY, NOTOSANS, OPENDYSLEXIC, LEXENDDECA, BITTER, CHAREINK, USER_SD.
- [EXPLICIT] CrossPointSettings::FONT_SIZE (line 172) — enum: SMALL, MEDIUM, LARGE, EXTRA_LARGE.
- [EXPLICIT] CrossPointSettings::LINE_COMPRESSION (line 173) — enum: TIGHT, NORMAL, WIDE.
- [EXPLICIT] CrossPointSettings::PARAGRAPH_ALIGNMENT (line 174) — enum: JUSTIFIED, LEFT_ALIGN, CENTER_ALIGN, RIGHT_ALIGN, BOOK_STYLE.
- [EXPLICIT] CrossPointSettings::REFRESH_FREQUENCY (line 184) — enum: REFRESH_1, REFRESH_5, REFRESH_10, REFRESH_15, REFRESH_30.
- [EXPLICIT] CrossPointSettings::SHORT_PWRBTN (line 194) — enum: IGNORE, SLEEP, PAGE_TURN, SELECT, FORCE_REFRESH, TOGGLE_FONT, TOGGLE_GUIDE_DOTS, etc.
- [EXPLICIT] CrossPointSettings::HIDE_BATTERY_PERCENTAGE (line 219) — enum: HIDE_NEVER, HIDE_READER, HIDE_ALWAYS.
- [EXPLICIT] CrossPointSettings::UI_THEME (line 220) — enum: CLASSIC, LYRA, LYRA_EXTENDED, FORK_DRIFT, POKEMON_PARTY, MINIMAL, LYRA_CAROUSEL, TERMINAL, FLOW.
- [EXPLICIT] CrossPointSettings::RECENT_BOOKS_VIEW (line 231) — enum: RECENT_BOOKS_LIST, RECENT_BOOKS_GRID.
- [EXPLICIT] CrossPointSettings::DARK_MODE_SCOPE (line 232) — enum: DARK_OFF, DARK_READER_ONLY, DARK_EVERYWHERE.
- [EXPLICIT] CrossPointSettings::LONG_PRESS_BUTTON_BEHAVIOR (line 235) — enum: OFF, CHAPTER_SKIP, ORIENTATION_CHANGE.
- [EXPLICIT] CrossPointSettings::TIME_MODE (line 241) — enum: TIME_MODE_UTC, TIME_MODE_LOCAL, TIME_MODE_MANUAL.
- [EXPLICIT] CrossPointSettings::RELEASE_CHANNEL (line 245) — enum: RELEASE_STABLE, RELEASE_NIGHTLY, RELEASE_LATEST_SUCCESSFUL, RELEASE_LATEST_SUCCESSFUL_FACTORY_RESET.
- [EXPLICIT] CrossPointSettings::BACKGROUND_SERVER_MODE (line 255) — enum: BACKGROUND_SERVER_OFF, BACKGROUND_SERVER_SMART.
- [EXPLICIT] CrossPointSettings::OPDS_FILENAME_FORMAT (line 256) — enum: OPDS_FILENAME_AUTHOR_TITLE, OPDS_FILENAME_TITLE_AUTHOR.
- [EXPLICIT] CrossPointSettings::GLOBAL_STATUS_BAR_MODE (line 262) — enum: GLOBAL_STATUS_BAR_OFF, GLOBAL_STATUS_BAR_ON, GLOBAL_STATUS_BAR_NO_SLEEP.
- [EXPLICIT] CrossPointSettings::LONG_PRESS_MENU_ACTION (line 273) — enum: LONG_MENU_OFF, LONG_MENU_SLEEP, LONG_MENU_CHANGE_FONT, etc.
- [EXPLICIT] CrossPointSettings::GLOBAL_STATUS_BAR_POSITION (line 294) — enum: STATUS_BAR_ON, STATUS_BAR_READER_ONLY, STATUS_BAR_OFF.
- [ONE-WAY] CrossPointSettings::clockHasBeenSynced (line 339) — states: 0 → 1. Set once NTP sync succeeds; persisted in settings.json. Gates whether RTC time is considered calibrated.
- [HYBRID] CrossPointSettings::darkMode, darkModeScope (line 406, 407) — darkMode is legacy mirror synchronized to (darkModeScope == DARK_EVERYWHERE). Controlled via syncDarkModeLegacyField() and toggleReaderDarkMode().
- [HYBRID] CrossPointSettings::terminusSleepEnabled (line 448) — legacy boolean synchronized with whether TERMINUS_SLEEP is active in sleepScreen/sleepScreenReader/sleepScreenHome.
- [NULLABLE] CrossPointSettings::sdFontIdResolver, sdFontResolverCtx (line 511, 512) — function pointer callback set by SdCardFontSystem::begin(). Gates resolving SD card font IDs in getReaderFontId().

### src/CrossPointState.cpp
lines: 130   read: full
- see src/CrossPointState.h

### src/CrossPointState.h
lines: 83   read: full
- [LATCH] CrossPointState::pendingScreenshot (line 21) — states: false → true. Set by screenshot trigger; consumed and cleared after saving screen capture. Gates screenshot dump.
- [LATCH] CrossPointState::pendingBookmarkSpine, pendingBookmarkProgress (line 24, 25) — states: NONE (-1) ↔ valid index/progress. Set when bookmark picked from Home; consumed when opening reader. Gates jumping to bookmark on next book load.
- [LATCH] CrossPointState::pendingHomeFullRefresh (line 26) — states: false → true. Set in goHome() when leaving reader (ActivityManager.cpp:409); consumed in HomeActivity::render. Gates full e-ink refresh on returning to home.
- [LATCH] CrossPointState::transparentSleepRestoredOnWake (line 34) — states: false ↔ true. Set in BootActivity::onEnter() (BootActivity.cpp:28); consumed and cleared by consumeTransparentSleepWakePaint() (line 47-53). Gates skipping initial display clear/repaint after transparent sleep.
- [HANDSHAKE] CrossPointState::pendingFileTransfer (line 67) — states: false ↔ true (std::atomic<bool>). Set by HTTP POST /api/transfer-mode handler, drained by main loop to transition to File Transfer screen.
- [FLAGS] CrossPointState::fileTransferScreenActive (line 70) — states: false ↔ true (std::atomic<bool>). Set true while File Transfer activity runs; gates HTTP transfer-mode endpoint responses.
- [HANDSHAKE] CrossPointState::hasPendingAlert, pendingAlertGoHomeOnBack, pendingAlertTitle, pendingAlertBody (line 72-75) — states: empty ↔ alert queued. Set by background tasks; consumed in ActivityManager::loop() (ActivityManager.cpp:240-243) to push AlertActivity.
- [HANDSHAKE] CrossPointState::pendingOpenPath (line 78) — states: empty ↔ path string. Set via setPendingOpenPath(); drained via takePendingOpenPath(). Gates background opening of requested books.
- [HANDSHAKE] CrossPointState::pendingPageTurn (line 79) — states: 0 ↔ -1/+1. Set via setPendingPageTurn(); drained via takePendingPageTurn(). Gates remote page turn requests.
- [LATCH] CrossPointState::wifiAutoConnectWaitingForNewCredential (line 28) — states: false ↔ true. Gates background wifi reconnection logic.

### src/FontInstaller.cpp
lines: 164   read: full
- see src/FontInstaller.h

### src/FontInstaller.h
lines: 59   read: full
- [EXPLICIT] FontInstaller::Error (line 12) — enum class: OK, INVALID_FAMILY_NAME, INVALID_FILE, SD_WRITE_ERROR, MAX_FAMILIES_REACHED.

### src/JsonSettingsIO.cpp
lines: 438   read: full
- none

### src/JsonSettingsIO.h
lines: 44   read: full
- none

### src/MappedInputManager.cpp
lines: 539   read: full
- see src/MappedInputManager.h
- [FLAGS] MappedInputManager::updatePowerTapState (line 187-225) — multi-phase state machine using pendingPowerRelease, pendingPowerReleaseMs, doubleTapReady, doubleTapReadyMs, powerReleaseConsumed: idle → pendingPowerRelease (first tap, timer started) → doubleTapReady (second tap arrived within POWER_DOUBLE_TAP_MS 250ms) → consumed by consumePowerConfirm() (single tap timeout expired), consumePowerDoubleTap() (double tap action), or consumePowerBack() (back action).

### src/MappedInputManager.h
lines: 97   read: full
- [EXPLICIT] MappedInputManager::Button (line 13) — enum class: Back, Confirm, Left, Right, Up, Down, Power, PageBack, PageForward, NavNext, NavPrevious.
- [FLAGS] MappedInputManager::readerMode (line 72) — states: false ↔ true. Set via setReaderMode(bool); gates dual-side button remapping in wasPressed(), wasReleased(), isPressed(), mapLabels().
- [LATCH] MappedInputManager::suppressBackRelease, suppressConfirmRelease (line 73, 74) — states: false ↔ true. Set via suppressNextBackRelease() / suppressNextConfirmRelease(); consumed and cleared in wasReleased() (MappedInputManager.cpp:300, 306) or clearTransientState(). Gates suppressing button release after screen transitions.
- [FLAGS] MappedInputManager::pendingPowerRelease, doubleTapReady, powerReleaseConsumed, pendingPowerReleaseMs, doubleTapReadyMs (line 75-79) — see MappedInputManager.cpp.
- [FLAGS] MappedInputManager::physConfirmTracker (line 81) — PhysicalConfirmTracker tracking hold duration of physical confirm button for reader dual-side layout.

### src/OpdsServerStore.cpp
lines: 119   read: full
- see src/OpdsServerStore.h

### src/OpdsServerStore.h
lines: 63   read: full
- [ONE-WAY] OpdsServerStore::loadedThisBoot_ (line 31) — states: false → true. Initialized false; set in loadFromFile() (OpdsServerStore.cpp:41, 48). Gates ensureLoaded() avoiding repeated disk loads.
- [LATCH] OpdsServerStore::dirty_ (line 32) — states: false ↔ true. Set true in markDirty() and mutation methods (addServer, updateServer, removeServer); cleared in loadFromFile(). Gates ensureLoaded() reloading from disk when invalidated.

### src/SdCardFontSystem.cpp
lines: 111   read: full
- see src/SdCardFontSystem.h

### src/SdCardFontSystem.h
lines: 55   read: full
- [HANDSHAKE] SdCardFontSystem::registryDirty_ (line 51) — states: false ↔ true (std::atomic<bool>). Set true in markRegistryDirty() from web server task; consumed and cleared via exchange(false) in refreshIfDirty() and ensureLoaded(). Gates re-scanning SD font registry and reloading font family.

### src/SettingInfo.h
lines: 291   read: full
- [EXPLICIT] SettingType (line 12) — enum class: TOGGLE, ENUM, ACTION, VALUE, STRING, SECTION_HEADER.
- [EXPLICIT] SettingAction (line 14) — enum class: None, RemapFrontButtons, CustomiseStatusBar, KOReaderSync, OPDSBrowser, PokemonParty, Network, ClearCache, CheckForUpdates, SdFirmwareUpdate, Language, FactoryReset, ValidateSleepImages, ResetSettings, ClearWifiNetworks, ClearLogs, ClearCrashes, SwitchToTrmnl, DownloadFonts, TerminusSetup, ScreenClean, BackupSettings, RestoreSettings.

### src/SettingsList.h
lines: 1109   read: full
- none

### src/SettingsSerializer.cpp
lines: 318   read: full
- none

### src/SettingsSerializer.h
lines: 23   read: full
- none

### src/SilentRestart.h
lines: 11   read: full
- none

### src/SpiBusMutex.cpp
lines: 35   read: full
- none

### src/activities/Activity.cpp
lines: 49   read: full
- see src/activities/Activity.h

### src/activities/Activity.h
lines: 88   read: full
- [SUSPECT] Activity::renderPending (line 43) — read at MarkdownReaderActivity.cpp:158, no writer anywhere in repo (grep confirmed).
- [NULLABLE] Activity::embeddedActivityLauncher, embeddedActivityLauncherContext, embeddedActivityLauncherSource (line 44-46) — static function pointer callback and context set by host container in setEmbeddedActivityLauncher(); gates forwarding startActivityForResult through host (Activity.cpp:21, 38).

### src/activities/ActivityManager.cpp
lines: 591   read: full
- see src/activities/ActivityManager.h
- [LOCAL-LOOP] ActivityManager::renderTaskLoop (line 88-108) — background task loop blocked on ulTaskNotifyTake(pdTRUE, portMAX_DELAY); acquires RenderLock, executes currentActivity->render(), and signals waitingTaskHandle if present.

### src/activities/ActivityManager.h
lines: 144   read: full
- [EXPLICIT] ActivityManager::PendingAction (line 47) — enum class: None, Push, Pop, Replace, OpenReader.
- [HYBRID] ActivityManager::pendingAction, pendingActivity, pendingReaderPath (line 46-49) — states: None → Push/Pop/Replace/OpenReader with corresponding activity/path. Set in pushActivity(), popActivity(), replaceActivity(), goToReader(); processed and cleared in loop() (ActivityManager.cpp:123-234). Gates deferred activity lifecycle transitions.
- [LATCH] ActivityManager::requestedUpdate (line 68) — states: false ↔ true. Set in requestUpdate(false) (ActivityManager.cpp:515); cleared and signals renderTaskHandle in loop() (L245-251). Gates deferred UI rendering at end of main loop frame.
- [HANDSHAKE] ActivityManager::waitingTaskHandle (line 60) — states: nullptr ↔ waiting TaskHandle. Set in requestUpdateAndWait() (ActivityManager.cpp:531); cleared and signaled with xTaskNotify in renderTaskLoop() (L101-105). Gates blocking until render task completes.
- [NULLABLE] ActivityManager::currentActivity, stackActivities (line 40, 41) — active activity and stack of paused parent activities. Gates loop, rendering, and auto-sleep policies.
- [NULLABLE] ActivityManager::backgroundServer (line 141) — states: nullptr ↔ running server instance. Set in startBackgroundWebServer(), cleared in stopBackgroundWebServer(). Gates background HTTP request handling in loop() (ActivityManager.cpp:119-121).

### src/activities/ActivityResult.h
lines: 96   read: full
- none

### src/activities/ActivityWithSubactivity.cpp
lines: 88   read: full
- see src/activities/ActivityWithSubactivity.h

### src/activities/ActivityWithSubactivity.h
lines: 24   read: full
- [NULLABLE] ActivityWithSubactivity::subActivity (line 8) — states: nullptr ↔ active child activity. Set in enterNewActivity(); cleared in exitActivity() / applyPendingSubActivityTransition(). Gates loop execution and suppresses parent requestUpdate() calls.
- [LATCH] ActivityWithSubactivity::isLoopingSubActivity (line 9) — states: false ↔ true. Set true before subActivity->loop(), cleared after (ActivityWithSubactivity.cpp:64, 66). Gates deferring exitActivity() or enterNewActivity() into pending state to prevent self-deletion mid-loop.
- [LATCH] ActivityWithSubactivity::pendingExit (line 10) — states: false ↔ true. Set true when exitActivity() or enterNewActivity() is called while isLoopingSubActivity is true; processed and cleared in applyPendingSubActivityTransition() (L34). Gates deferred destruction of subactivity.
- [NULLABLE] ActivityWithSubactivity::pendingSubActivity (line 11) — states: nullptr ↔ deferred child activity. Set in enterNewActivity(); moved to subActivity in applyPendingSubActivityTransition() (L37). Gates deferred subactivity replacement.

### src/activities/AnkiActivity.cpp
lines: 375   read: full
- see src/activities/AnkiActivity.h

### src/activities/AnkiActivity.h
lines: 55   read: full
- [EXPLICIT] AnkiActivity::Mode (line 22) — enum class: Hub, ReaderCards, CsvDeck.
- [HYBRID] AnkiActivity::mode, hubIndex (line 29, 30) — active UI mode. On enter: Hub (or ReaderCards if deckPaths empty); Confirm in Hub switches to ReaderCards or CsvDeck; Back switches back to Hub or exits to home.
- [LATCH] AnkiActivity::showingBack, selectedIndex (line 33, 34) — states: showingBack false ↔ true (card front vs back). Toggled on Confirm in ReaderCards mode (AnkiActivity.cpp:152). Gates displaying front prompt vs back answer and read count.
- [LATCH] AnkiActivity::csvShowingBack, csvQueuePos (line 42, 43) — states: csvShowingBack false ↔ true (card front vs back). Toggled on Confirm in CsvDeck mode (AnkiActivity.cpp:175). Gates displaying CSV front vs back.

### src/activities/RenderLock.h
lines: 17   read: full
- [LATCH] RenderLock::isLocked (line 7) — states: false ↔ true. Set true in constructor upon taking activityManager.renderingMutex (ActivityManager.cpp:544); cleared in unlock() or destructor (L560, 575). Gates mutex release on scope exit.

### src/activities/TaskShutdown.h
lines: 24   read: full
- [HANDSHAKE] TaskShutdown::requestExit (line 12) — coordination protocol between caller and task: sets exitRequested = true, loops polling taskHasExited with delay up to kExitTimeoutMs (2000ms), and calls vTaskDelete if timed out.

### src/activities/ble_page_turner/BlePageTurnerActivity.cpp
lines: 77   read: full
- see src/activities/ble_page_turner/BlePageTurnerActivity.h

### src/activities/ble_page_turner/BlePageTurnerActivity.h
lines: 19   read: full
- [EDGE] BlePageTurnerActivity::isConnected (line 18) — states: false ↔ true. Updated in loop() when blePageTurner.isConnected() differs from isConnected (BlePageTurnerActivity.cpp:32-34). Gates sending BLE page turns and toggles UI between Advertising and Connected.

### src/activities/books/BooksTabActivity.cpp
lines: 132   read: full
- see src/activities/books/BooksTabActivity.h

### src/activities/books/BooksTabActivity.h
lines: 44   read: full
- [EXPLICIT] BooksTabActivity::selectedTab (line 34) — states: kRecentTab (0), kFilesTab (1), kOpdsTab (2), kSettingsTab (3). Changed via selectAdjacentTab() (BooksTabActivity.cpp:79). Gates instantiation of activeChild view.
- [LATCH] BooksTabActivity::stripFocused (line 35) — states: false ↔ true. Set true on Up when activeChild->atNavigationTop() (BooksTabActivity.cpp:105); cleared on Confirm or Down (L98). Gates whether Left/Right navigates tabs or passes through to activeChild.
- [NULLABLE] BooksTabActivity::activeChild (line 33) — states: nullptr ↔ active TabView child. Created in createChild(), destroyed in destroyChild().

### src/activities/books/BooksTabModel.h
lines: 58   read: full
- none

### src/activities/books/TabView.h
lines: 27   read: full
- none

### src/activities/boot_sleep/BootActivity.cpp
lines: 44   read: full
- see src/activities/boot_sleep/BootActivity.h

### src/activities/boot_sleep/BootActivity.h
lines: 9   read: full
- none

### src/activities/boot_sleep/BrandScreen.h
lines: 29   read: full
- none

### src/activities/boot_sleep/HaikuClockData.h
lines: 7392   read: GENERATED-DATA
- none

### src/activities/boot_sleep/RomanClockFontRenderer.h
lines: 278   read: full
- none

### src/activities/boot_sleep/SleepActivity.cpp
lines: 1839   read: full
- see src/activities/boot_sleep/SleepActivity.h
- [NULLABLE] SleepActivity::renderSleepScreenCover::SleepImageCache (line 74-121) — static cache struct holding imagePath, buffer, and bufferSize. Populated at L105, cleared at L120. Caches decoded sleep cover buffer across renders to prevent redundant SD decompression.
- [NULLABLE] SleepActivity::renderSleepScreenCover::SleepLandscapeScope (line 123-149) — RAII orientation scope holding originalWidth, originalHeight, and applied. Applies temporary landscape orientation for sleep cover rendering, restored in destructor.

### src/activities/boot_sleep/SleepActivity.h
lines: 98   read: full
- [EXPLICIT] SleepActivity::PinnedImageRenderStage (line 55-61) — enum: Clean, Drawing, Dirty, Error. Explicit render pipeline state for pinned image rendering.
- [HYBRID] SleepActivity::selectedPinnedImageRenderStage_ (line 62) — PinnedImageRenderStage value tracking multi-stage pinned image drawing pipeline. Reset at SleepActivity.cpp:1159, transitioned at SleepActivity.cpp:1185, 1205. Gates incremental rendering passes and error fallbacks.

### src/activities/boot_sleep/SleepExtensionHooks.cpp
lines: 9   read: full
- none

### src/activities/boot_sleep/SleepExtensionHooks.h
lines: 19   read: full
- none

### src/activities/browser/OpdsBookBrowserActivity.cpp
lines: 763   read: full
- see src/activities/browser/OpdsBookBrowserActivity.h
- [NULLABLE] OpdsBookBrowserActivity::resolveSearchTemplate::cachedTemplate, cachedResolved (line 700, 701) — static string cache gating expensive URL percent-encoding and template expansion for repetitive search queries.

### src/activities/browser/OpdsBookBrowserActivity.h
lines: 92   read: full
- [EXPLICIT] OpdsBookBrowserActivity::state (line 33) — enum State: FEED_LOADING, FEED_READY, ACQUISITION_DOWNLOADING, ERROR. Explicit high-level lifecycle state machine.
- [EXPLICIT] OpdsBookBrowserActivity::pendingAction (line 42) — enum PendingAction: NONE, OPEN_BOOK, FETCH_COVER, RELOAD_FEED. Explicit action deferred to next loop iteration.
- [EDGE] OpdsBookBrowserActivity::consumeConfirm (line 51) — states: false → true → false. Set at OpdsBookBrowserActivity.cpp:188, cleared at L202. One-shot edge detector preventing button bounce / double-action on sub-activity exit.
- [EDGE] OpdsBookBrowserActivity::consumeBack (line 52) — states: false → true → false. Set at OpdsBookBrowserActivity.cpp:192, cleared at L205. One-shot edge detector preventing back button release from cascading up the navigation stack.
- [LATCH] OpdsBookBrowserActivity::showingCachedCatalog (line 53) — states: false → true → false. Set at OpdsBookBrowserActivity.cpp:278 when SD catalog cache is loaded, cleared at L306 on refresh. Gates whether network fetch can be skipped.
- [TIMER] OpdsBookBrowserActivity::confirmPressStartMs (line 54) — timestamp of Confirm button press start (set at OpdsBookBrowserActivity.cpp:211, reset to 0 at L219). Gates long-press threshold detection for downloading/opening books.
- [LATCH] OpdsBookBrowserActivity::catalogTruncated (line 55) — states: false → true. Set at OpdsBookBrowserActivity.cpp:322 when catalog entries exceed memory cap. Gates display of "catalog truncated" UI warning badge.

### src/activities/home/AlertActivity.cpp
lines: 51   read: full
- see src/activities/home/AlertActivity.h

### src/activities/home/AlertActivity.h
lines: 15   read: full
- [ONE-WAY] AlertActivity::goHomeOnBack (line 14) — bool constructor flag, set at construction. Never mutated. When true, BACK button release navigates directly to HomeActivity instead of popping the activity stack.

### src/activities/home/BookmarksHomeActivity.cpp
lines: 165   read: full
- see src/activities/home/BookmarksHomeActivity.h

### src/activities/home/BookmarksHomeActivity.h
lines: 35   read: full
- [EDGE] BookmarksHomeActivity::longPressOpenHandled (line 34) — states: false → true → false. Set at BookmarksHomeActivity.cpp:115 when long press on bookmark item opens reader, reset at L125 on button release. Suppresses standard short-press confirm action on button release.

### src/activities/home/CrashActivity.cpp
lines: 76   read: full
- none

### src/activities/home/CrashActivity.h
lines: 15   read: full
- none

### src/activities/home/FileBrowserActionActivity.cpp
lines: 67   read: full
- see src/activities/home/FileBrowserActionActivity.h

### src/activities/home/FileBrowserActionActivity.h
lines: 43   read: full
- [EDGE] FileBrowserActionActivity::ignoreConfirmRelease (line 39) — states: false → true → false. Set at FileBrowserActionActivity.cpp:19 on entry if Confirm button is currently held down, cleared at L35 once released. Edge filter preventing the Confirm release that opened this action menu from triggering an item in it.

### src/activities/home/FileBrowserActivity.cpp
lines: 724   read: full
- see src/activities/home/FileBrowserActivity.h
- [LOCAL-LOOP] FileBrowserActivity::render::progress scan (line 516-544) — loop scanning directory items against BookProgress cache to lazily attach reading progress percentages.

### src/activities/home/FileBrowserActivity.h
lines: 61   read: full
- [EXPLICIT] FileBrowserActivity::mode (line 33) — enum Mode: Files, Folders. Explicit toggle controlling file selection vs directory navigation.
- [EDGE] FileBrowserActivity::lockNextConfirmRelease (line 38) — states: false → true → false. Set at FileBrowserActivity.cpp:328, cleared at L337 on release. Edge latch preventing re-entrant Confirm clicks when entering directory.
- [EDGE] FileBrowserActivity::lockLongPressBack (line 39) — states: false → true → false. Set at FileBrowserActivity.cpp:385, cleared at L397. Edge latch suppressing Back action if button was held past long-press threshold.
- [EDGE] FileBrowserActivity::longPressBackHandled (line 40) — states: false → true → false. Set at FileBrowserActivity.cpp:388, cleared at L399. Edge latch preventing short-press Back handling after long-press navigation to root directory.
- [EDGE] FileBrowserActivity::longPressConfirmHandled (line 41) — states: false → true → false. Set at FileBrowserActivity.cpp:331, cleared at L341. Edge latch preventing short-press Confirm handling after long-press opens file actions.
- [TIMER] FileBrowserActivity::pendingCompletedFeedback, completedFeedbackIsFinished, completedFeedbackShowTime (line 52-54) — feedback popup display latch, completion status bool, and start timestamp. Set at FileBrowserActivity.cpp:307, timed for 1200ms at L596-608. Gates rendering of mark-as-finished feedback overlay.

### src/activities/home/HomeActivity.cpp
lines: 2058   read: full
- see src/activities/home/HomeActivity.h
- [NULLABLE] HomeActivity::coverBuffer (line 82) — static std::unique_ptr<uint8_t[]> cover buffer cache, reused across carousel renders, cleared on memory pressure.
- [LATCH] HomeActivity::recentsLoading (line 84) — static bool latch gating background recent books thumbnail preload.

### src/activities/home/HomeActivity.h
lines: 188   read: full
- [EXPLICIT] HomeActivity::HomeMenuId (line 47-58) — enum: Read, Library, Store, Settings, etc. Explicit menu item identifier enum.
- [FLAGS] HomeActivity::inButtonGrid, focusedButtonRow, focusedButtonCol (line 129, 131, 132) — boolean mode plus grid row/col indices gating navigation focus between carousel and bottom button grid.
- [ONE-WAY] HomeActivity::firstRenderDone (line 134) — states: false → true. Set at HomeActivity.cpp:218 after initial frame render. Gates suppression of redundant full-screen clears on subsequent updates.
- [LATCH] HomeActivity::carouselWarmupPending (line 136) — states: false → true → false. Set at HomeActivity.cpp:230, cleared at L340 once cache warmed up. Gates background rendering of adjacent carousel book cards.
- [LATCH] HomeActivity::coverDecodePending (line 137) — states: false → true → false. Set at HomeActivity.cpp:410, cleared at L465. Gates async cover bitmap decoding between input ticks.
- [LATCH] HomeActivity::bookProgressCached (line 138) — states: false → true → false. Set at HomeActivity.cpp:480, cleared on book list changes. Gates disk lookup of book reading progress percentages.
- [NULLABLE] HomeActivity::s_coverCache (line 155-165) — static cache array of decoded cover bitmaps, invalidated on book list change or memory pressure.
- [SUSPECT] HomeActivity::updateRequired (line 81) — declared as `bool updateRequired = false;`, never read or written anywhere in the repository (verified by whole-repo grep). Dead field.

### src/activities/home/HomeBackgroundServerPolicy.h
lines: 20   read: full
- none

### src/activities/home/HomeCarouselCache.cpp
lines: 316   read: full
- see src/activities/home/HomeCarouselCache.h
- [LOCAL-LOOP] HomeCarouselCache::warmup::renderLoop (line 145-210) — multi-iteration frame render loop pre-rendering adjacent carousel card frames into ring buffer slots.

### src/activities/home/HomeCarouselCache.h
lines: 100   read: full
- [NULLABLE] HomeCarouselCache::frames, frameBookIdx, frameCount (line 74, 76, 78) — ring buffer of pre-rendered carousel card framebuffers, indexed by book index. Populated during warmup, cleared on invalidate(). Gates instantaneous carousel scrolling without rendering latency.
- [TOKEN] HomeCarouselCache::lastCenterIdx (line 80) — int index tracking active book position; invalidates or shifts cached frame window on movement.
- [TOKEN] HomeCarouselCache::key, keyHash (line 82, 84) — generation hash and key struct. Compared before reusing cache slots; mismatches trigger full cache invalidation.

### src/activities/home/HomeCoverCachePolicy.h
lines: 63   read: full
- none

### src/activities/home/HomeExtras.cpp
lines: 98   read: full
- none

### src/activities/home/HomeExtras.h
lines: 30   read: full
- none

### src/activities/home/MyLibraryActivity.cpp
lines: 608   read: full
- see src/activities/home/MyLibraryActivity.h
- [LOCAL-LOOP] MyLibraryActivity::renderView (line 320-375) — display loop rendering paginated book rows/cards based on active tab and viewMode.

### src/activities/home/MyLibraryActivity.h
lines: 88   read: full
- [EXPLICIT] MyLibraryActivity::currentTab (line 29) — enum Tab: Books, Series, Authors, Collections. Explicit tab navigation state.
- [EXPLICIT] MyLibraryActivity::viewMode (line 30) — enum ViewMode: List, Grid. Explicit layout mode for library items.
- [SUSPECT] MyLibraryActivity::pendingSubActivityExit (line 24) — declared as `bool pendingSubActivityExit = false;`, never read or written anywhere in the repository (verified by whole-repo grep). Dead field.

### src/activities/home/NotesActivity.cpp
lines: 170   read: full
- see src/activities/home/NotesActivity.h

### src/activities/home/NotesActivity.h
lines: 40   read: full
- [LATCH] NotesActivity::dirty (line 36) — states: false → true → false. Set at NotesActivity.cpp:65 when note content or title is edited, cleared at L142 upon saving to disk. Gates disk write on activity exit.

### src/activities/home/PokemonAssignActivity.cpp
lines: 177   read: full
- see src/activities/home/PokemonAssignActivity.h

### src/activities/home/PokemonAssignActivity.h
lines: 48   read: full
- [EXPLICIT] PokemonAssignActivity::phase_ (line 42) — enum class Phase: SelectBook, ConfirmAssignment, Completed. Explicit 3-phase assignment wizard machine.
- [NULLABLE] PokemonAssignActivity::chosenBookIndex_ (line 43) — std::optional<size_t> holding selected book index; set when transitioning from SelectBook to ConfirmAssignment, gating assignment write in Completed.

### src/activities/home/RecentBooksActivity.cpp
lines: 310   read: full
- see src/activities/home/RecentBooksActivity.h

### src/activities/home/RecentBooksActivity.h
lines: 56   read: full
- [LATCH] RecentBooksActivity::partyMode (line 33) — states: false → true → false. Toggled by special input combo (RecentBooksActivity.cpp:180). Gates party-mode rendering animations and alternate UI theme.
- [SUSPECT] RecentBooksActivity::longPressFired (line 34) — declared as `bool longPressFired = false;`, never read or written anywhere in the repository (verified by whole-repo grep). Dead field.

### src/activities/home/RecentBooksGridActivity.cpp
lines: 530   read: full
- see src/activities/home/RecentBooksGridActivity.h
- [LOCAL-LOOP] RecentBooksGridActivity::render (line 280-345) — paginated grid layout loop computing thumbnail bounds and reading percentages for active page window.

### src/activities/home/RecentBooksGridActivity.h
lines: 46   read: full
- [TOKEN] RecentBooksGridActivity::loadedPageStart (line 38) — int page offset token; compared against current selector index to detect page boundary crossings and trigger grid redraw.
- [EDGE] RecentBooksGridActivity::previousSelectorIndex (line 39) — int tracking previously selected grid cell to compute minimal partial redraw rectangle.
- [LATCH] RecentBooksGridActivity::recentBookProgressLoaded (line 40) — states: false → true. Set at RecentBooksGridActivity.cpp:142 after reading progress for visible books is cached. Suppresses redundant progress file queries.

### src/activities/network/CalibreConnectActivity.cpp
lines: 260   read: full
- see src/activities/network/CalibreConnectActivity.h

### src/activities/network/CalibreConnectActivity.h
lines: 48   read: full
- [EXPLICIT] CalibreConnectActivity::state (line 25) — enum State: CONNECTING_WIFI, STARTING_SERVER, WAITING_FOR_CALIBRE, SYNCING, DONE, FAILED. Explicit network connection lifecycle state machine.
- [NULLABLE] CalibreConnectActivity::webServer (line 34) — std::unique_ptr<CalibreWebServer>, non-null only while in WAITING_FOR_CALIBRE and SYNCING phases.
- [TIMER] CalibreConnectActivity::lastCompleteAt (line 42) — unsigned long timestamp recorded when sync completes. Used with timeout to gate transition to DONE.
- [TIMER] CalibreConnectActivity::lastProcessedCompleteAt (line 43) — unsigned long timestamp tracking last progress UI update, gating throttled status redraws.
- [LATCH] CalibreConnectActivity::exitRequested (line 44) — states: false → true. Set on user cancel or completion, gating clean server shutdown before popping activity.

### src/activities/network/CrossPointWebServerActivity.cpp
lines: 734   read: full
- see src/activities/network/CrossPointWebServerActivity.h
- [LATCH] CrossPointWebServerActivity::foregroundTimeSyncRunning (line 44) — static bool latch gating background NTP time synchronization thread. Set at L380, cleared at L410. Prevents concurrent time sync runs.
- [TIMER] CrossPointWebServerActivity::lastWifiCheck (line 52) — static unsigned long timestamp pacing periodic Wi-Fi signal strength and association polling (every 3000ms).

### src/activities/network/CrossPointWebServerActivity.h
lines: 93   read: full
- [EXPLICIT] CrossPointWebServerActivity::state (line 45) — enum State: STARTING_AP, CONNECTING_STA, RUNNING, FAILED. Explicit HTTP server operational state machine.
- [NULLABLE] CrossPointWebServerActivity::webServer (line 55) — std::unique_ptr<CrossPointWebServer>, instantiated in STARTING_AP/CONNECTING_STA, destroyed in teardown.
- [FLAGS] CrossPointWebServerActivity::joinCurrentNetwork, lingerSeenRequests (line 62, 63) — connection mode toggle and request presence latch. Together with lingerLastActivityMs gate post-disconnect server linger before shutdown.
- [TIMER] CrossPointWebServerActivity::lingerLastActivityMs (line 64) — timestamp of last observed client HTTP request. Gates idle server linger timeout.
- [TIMER] CrossPointWebServerActivity::consecutiveDisconnects, firstDisconnectAt (line 72, 73) — disconnect counter and start timestamp gating reconnection retry backoff and failure transition.
- [EDGE] CrossPointWebServerActivity::lastWifiBars (line 78) — int8_t tracking prior RSSI bar count to trigger status bar redraws only on signal level changes.
- [TIMER] CrossPointWebServerActivity::lastCompleteAt (line 82) — timestamp recorded on upload complete, gating delayed UI status banner clear.

### src/activities/network/NetworkModeSelectionActivity.cpp
lines: 90   read: full
- see src/activities/network/NetworkModeSelectionActivity.h

### src/activities/network/NetworkModeSelectionActivity.h
lines: 23   read: full
- [EXPLICIT] NetworkModeSelectionActivity::NetworkMode (line 15-20) — enum: Station, AccessPoint, Bluetooth. Explicit user selection mode for network transport.

### src/activities/network/WifiSelectionActivity.cpp
lines: 1061   read: full
- see src/activities/network/WifiSelectionActivity.h
- [LOCAL-LOOP] WifiSelectionActivity::renderScanResults (line 450-510) — pagination and rendering loop for scanned Wi-Fi access points.

### src/activities/network/WifiSelectionActivity.h
lines: 166   read: full
- [EXPLICIT] WifiSelectionActivity::state (line 48) — enum State: SCANNING, SHOWING_RESULTS, CONNECTING, CONNECTED, FAILED, SAVED_LIST. Explicit Wi-Fi management state machine.
- [HYBRID] WifiSelectionActivity::radioStep, radioStepReadyAt (line 98, 99) — enum RadioStep (IDLE, POWER_OFF_WAIT, RESTART_DELAY, INIT_STA) plus millis deadline ladder gating non-blocking multi-step ESP32 Wi-Fi hardware reset sequence.
- [LATCH] WifiSelectionActivity::refreshingInBackground (line 104) — states: false → true → false. Set at WifiSelectionActivity.cpp:210 during background scan, cleared at L245 on completion. Gates UI loading spinner without blocking input.
- [LATCH] WifiSelectionActivity::backgroundReleaseFailed (line 105) — states: false → true. Set at WifiSelectionActivity.cpp:260 when background Wi-Fi coordinator fails to release radio lock. Gates error banner.
- [LOCAL-LOOP] WifiSelectionActivity::scanRetryCount (line 108) — retry counter bound by max scan attempts before transitioning state to FAILED.
- [TIMER] WifiSelectionActivity::connectionStartTime, connectFailureGraceUntilMs (line 112, 114) — connection initiation timestamp and failure grace deadline pacing connection timeout and suppressing premature failure prompts during IP acquisition.

### src/activities/reader/AnkiAddActivity.cpp
lines: 96   read: full
- see src/activities/reader/AnkiAddActivity.h

### src/activities/reader/AnkiAddActivity.h
lines: 21   read: full
- [LATCH] AnkiAddActivity::saved (line 19) — states: false → true. Set at AnkiAddActivity.cpp:68 after card is written to storage. Gates confirmation result reporting on activity teardown.

### src/activities/reader/BookReadingStats.cpp
lines: 28   read: full
- none

### src/activities/reader/BookReadingStats.h
lines: 21   read: full
- none

### src/activities/reader/BookStatsActivity.cpp
lines: 30   read: full
- none

### src/activities/reader/BookStatsActivity.h
lines: 20   read: full
- none

### src/activities/reader/BookStatsView.cpp
lines: 162   read: full
- none

### src/activities/reader/BookStatsView.h
lines: 12   read: full
- none

### src/activities/reader/ChapterPosition.h
lines: 16   read: full
- none

### src/activities/reader/ControlsOptionsActivity.cpp
lines: 259   read: full
- see src/activities/reader/ControlsOptionsActivity.h

### src/activities/reader/ControlsOptionsActivity.h
lines: 30   read: full
- [LATCH] ControlsOptionsActivity::readerSettingsChanged_ (line 27) — states: false → true. Set at ControlsOptionsActivity.cpp:185 when button mapping or gesture options change. Gates persisting settings to disk on exit.
- [NULLABLE] ControlsOptionsActivity::pageBuffer_ (line 28) — std::unique_ptr<uint8_t[]> framebuffer snapshot for background preview under menu dialog.

### src/activities/reader/DictionaryActivity.cpp
lines: 202   read: full
- see src/activities/reader/DictionaryActivity.h
- [LOCAL-LOOP] DictionaryActivity::renderDefinition (line 120-165) — pagination loop breaking definition text into viewable screen lines.

### src/activities/reader/DictionaryActivity.h
lines: 54   read: full
- [FLAGS] DictionaryActivity::showingDefinition, dictMissing (line 42, 43) — boolean pair encoding display mode: dictionary missing error vs searching vs definition viewer.
- [TOKEN] DictionaryActivity::scrollLine (line 45) — uint16_t vertical scroll line offset gating viewable text slice.
- [NULLABLE] DictionaryActivity::accessor (line 49) — std::unique_ptr<DictAccessor>, null until dictionary file is successfully mounted; gates query execution.

### src/activities/reader/EpubReaderActivity.cpp
lines: 3203   read: full
- see src/activities/reader/EpubReaderActivity.h
- [LOCAL-LOOP] EpubReaderActivity::loop (line 498-530) — idle task state machine coordinating truncated indexing retry, deferred silent next-chapter indexing, and post-index heap defragmentation recovery attempts across loop slices.
- [LOCAL-LOOP] EpubReaderActivity::queueCoverThumbBakeIfIdle (line 781-810) — idle task state machine checking lastReaderInputMs_ against kCoverThumbBakeIdleMs, verifying memory safety via CoverThumbHeapPolicy, and generating cover thumbnails during user reading pauses.

### src/activities/reader/EpubReaderActivity.h
lines: 254   read: full
- [NULLABLE] EpubReaderActivity::epub (line 97) — std::unique_ptr<Epub>, null until opened or on fatal load error; gates book rendering and lifecycle.
- [NULLABLE] EpubReaderActivity::section (line 98) — std::unique_ptr<Section>, null during spine changes or indexing; non-null when chapter layout is resident.
- [EDGE] EpubReaderActivity::longPressHandled (line 103) — states: false → true → false. Set on Back long press, cleared on release; suppresses standard short-press Back handling.
- [LATCH] EpubReaderActivity::automaticPageTurnActive (line 122) — states: false ↔ true. Toggled by menu action; gates timer-driven automated page advancement in loop().
- [TIMER] EpubReaderActivity::lastPageTurnTime, pageTurnDuration (line 123, 124) — millis timestamp and duration interval gating next automated page turn.
- [FLAGS] EpubReaderActivity::footnoteDepth, savedPositions (line 129, 130) — stack with depth up to 3 tracking nested hyperlink navigation locations; gates back-button footnote return behavior.
- [LATCH] EpubReaderActivity::pendingSilentIndexing (line 134) — states: false → true → false. Set when reaching penultimate chapter page; gates deferred background indexing of next chapter during idle or async display refresh.
- [LATCH] EpubReaderActivity::pendingReadFolderMove (line 145) — states: false → true → false. Set upon book completion if auto-move setting enabled; gates moving EPUB file to /Read/ on activity exit.
- [ONE-WAY] EpubReaderActivity::completionPromptShown (line 146) — states: false → true. Set once completion prompt is triggered; prevents duplicate prompts in the same session.
- [LATCH] EpubReaderActivity::pendingScreenshot (line 147) — states: false → true → false. Deferred screenshot trigger executed immediately after the next screen render.
- [LATCH] EpubReaderActivity::pendingPercentJump (line 149) — states: false → true → false. Set on percent-based jump; gates recalculation of target page once section is loaded.
- [EDGE] EpubReaderActivity::cachedVisibleTextOffset (line 151) — std::optional<uint32_t> reading position offset token consumed upon section load to restore position across font/margin changes.
- [EDGE] EpubReaderActivity::pendingPageJump (line 153) — std::optional<int> page target consumed upon chapter load to seek to specific page.
- [LOCAL-LOOP] EpubReaderActivity::pageLoadRetryCount, pageLoadRetrySpineIndex (line 155, 156) — retry counter bound by maxPageLoadRetryCount (2) to clear section cache and retry SD read before raising page load error.
- [LOCAL-LOOP] EpubReaderActivity::truncationRetrySpineIndex_ (line 158) — spine index latch gating single heap reclaim and rebuild retry on chapter truncation.
- [LATCH] EpubReaderActivity::truncatedIndexRetryPending_ (line 159) — states: false → true → false. Set on truncation during render, consumed in loop() to trigger heap reclaim and rebuild.
- [LATCH] EpubReaderActivity::heapDirtyFromIndexing_ (line 160) — states: false → true → false. Set after chapter build; gates post-indexing heap defragmentation check ladder in loop().
- [LOCAL-LOOP] EpubReaderActivity::heapDefragReclaimAttempts_ (line 161) — counter tracking post-index heap recovery attempts (up to 5).
- [TIMER] EpubReaderActivity::heapDefragRetryAfterMs_ (line 162) — millis deadline timestamp pacing consecutive post-index heap defragmentation attempts.
- [TIMER] EpubReaderActivity::pendingBookmarkFeedback, bookmarkFeedbackType, bookmarkFeedbackShowTime (line 166-168) — feedback popup display latch, type enum, and start timestamp gating 1200ms feedback banner.
- [LATCH] EpubReaderActivity::selectionMode (line 176) — states: false ↔ true. Toggled when entering/exiting text selection mode; swallows reader input and switches to selection cursor navigation.
- [LATCH] EpubReaderActivity::pendingCoverThumbBake_ (line 236) — states: false → true → false. Set on opening book at first page, cleared in loop() once thumbnail bake runs or on exit.
- [TIMER] EpubReaderActivity::lastReaderInputMs_ (line 237) — millis timestamp of last user input; compared with kCoverThumbBakeIdleMs (1500ms) to gate idle thumbnail baking.

### src/activities/reader/EpubReaderBookmarkListActivity.cpp
lines: 202   read: full
- see src/activities/reader/EpubReaderBookmarkListActivity.h
- [LATCH] EpubReaderBookmarkListActivity::longPressConfirmHandled (line 101, 108, 66) — states: false → true. Set at L101 when Confirm held >= 1000ms, cleared at L66 (activity callback) and L108 (Confirm release). Gates whether Confirm release opens bookmark action menu or triggers bookmark navigation.

### src/activities/reader/EpubReaderBookmarkListActivity.h
lines: 36   read: full
- [LATCH] EpubReaderBookmarkListActivity::longPressConfirmHandled (line 28) — states: false → true. Set when Confirm button held >= 1000ms, cleared on release. Gates suppressing selection jump on button release after action menu triggered.

### src/activities/reader/EpubReaderChapterSelectionActivity.cpp
lines: 195   read: full
- see src/activities/reader/EpubReaderChapterSelectionActivity.h
- none

### src/activities/reader/EpubReaderChapterSelectionActivity.h
lines: 49   read: full
- none

### src/activities/reader/EpubReaderFootnotesActivity.cpp
lines: 112   read: full
- see src/activities/reader/EpubReaderFootnotesActivity.h
- none

### src/activities/reader/EpubReaderFootnotesActivity.h
lines: 28   read: full
- none

### src/activities/reader/EpubReaderHighlightListActivity.cpp
lines: 205   read: full
- see src/activities/reader/EpubReaderHighlightListActivity.h
- [LATCH] EpubReaderHighlightListActivity::longPressConfirmHandled (line 105, 112, 67) — states: false → true. Set at L105 when Confirm held >= 1000ms, cleared at L67 (callback) and L112 (Confirm release). Gates whether Confirm release jumps to highlight or is swallowed after opening action menu.

### src/activities/reader/EpubReaderHighlightListActivity.h
lines: 35   read: full
- [LATCH] EpubReaderHighlightListActivity::longPressConfirmHandled (line 27) — states: false → true. Set when Confirm held for delete/action menu, cleared on release. Gates suppressing jump action on button release.

### src/activities/reader/EpubReaderMenuActivity.cpp
lines: 279   read: full
- see src/activities/reader/EpubReaderMenuActivity.h
- [NULLABLE] EpubReaderMenuActivity::savedPageBuffer (line 111, 142, 196) — states: nullptr → populated heap buffer → nullptr (moved to child activity). Captured at L111 on enter if heap allows, transferred to SELECT_TEXT at L196. Gates whether half-screen reader preview can be shown/refreshed in child options activities.

### src/activities/reader/EpubReaderMenuActivity.h
lines: 99   read: full
- [NULLABLE] EpubReaderMenuActivity::savedPageBuffer (line 97) — states: nullptr → populated buffer. Allocated in onEnter() if memory policy permits, moved out on SELECT_TEXT action. Gates passing background page snapshot to ReaderOptions/ControlsOptions/Selection activities.

### src/activities/reader/EpubReaderPercentSelectionActivity.cpp
lines: 96   read: full
- none

### src/activities/reader/EpubReaderPercentSelectionActivity.h
lines: 26   read: full
- none

### src/activities/reader/EpubReaderUtils.h
lines: 29   read: full
- none

### src/activities/reader/GlobalReadingStats.cpp
lines: 10   read: full
- none

### src/activities/reader/GlobalReadingStats.h
lines: 16   read: full
- none

### src/activities/reader/KOReaderSyncActivity.cpp
lines: 494   read: full
- see src/activities/reader/KOReaderSyncActivity.h
- [HANDSHAKE] KOReaderSyncActivity::syncTaskHandle, syncTaskExited (line 262, 275, 296-310) — states: nullptr/false → running TaskHandle / false → task sets syncTaskExited=true before vTaskDelete; onExit() waits for syncTaskExited before destroying activity. Cross-task synchronization gating safe destruction without use-after-free.
- [LATCH] KOReaderSyncActivity::lockInitialConfirmRelease (line 75, 81, 240) — states: false → true if Confirm pressed on enter (L240), cleared on release or unpressed (L81). Gates ignoring spurious Confirm release after activity entry.
- [LATCH] KOReaderSyncActivity::hasRemoteProgress (line 150, 167) — states: false → true when remote progress fetched successfully, false on 404 NOT_FOUND. Gates reloading EPUB to compare and map positions.
- [LOCAL-LOOP] KOReaderSyncActivity::onExit (line 297-309) — timeout polling loop waiting for background sync task completion.

### src/activities/reader/KOReaderSyncActivity.h
lines: 78   read: full
- [EXPLICIT] KOReaderSyncActivity::State (line 35-45, 52) — states: WIFI_SELECTION → CONNECTING → SYNCING → SHOWING_RESULT / UPLOADING / UPLOAD_COMPLETE / NO_REMOTE_PROGRESS / SYNC_FAILED / NO_CREDENTIALS. Explicit enum driving network sync lifecycle and screen rendering.
- [HANDSHAKE] KOReaderSyncActivity::syncTaskHandle, syncTaskExited (line 64, 65) — states: nullptr/false → task running / false → task completed / true. Gates safe activity destruction in onExit().
- [LATCH] KOReaderSyncActivity::lockInitialConfirmRelease (line 69) — states: false → true. Gates swallowing initial button release on activity launch.
- [SUSPECT] KOReaderSyncActivity::wifiActivated (line 67) — declared and initialized to false, never read or written anywhere in repo (grep confirmed).

### src/activities/reader/LinkStack.h
lines: 127   read: full
- [PARSER] LinkStack::depth (line 26) — states: 0 (empty) → 1..kMaxDepth (entries populated). Set in push(), decoded in decode(). Gates bounded link navigation stack history across EPUB links.

### src/activities/reader/MarkdownReaderActivity.cpp
lines: 837   read: full
- see src/activities/reader/MarkdownReaderActivity.h
- [FLAGS] MarkdownReaderActivity::useAstRenderer, htmlReady, astReady (line 98, 105, 107, 381, 410, 449) — states: false/false/false → AST parsed & selected or fallback to HTML. Gates rendering engine selection (MarkdownSection vs HtmlSection) and TOC navigation.
- [LATCH] MarkdownReaderActivity::hasSavedPage, savedPage (line 416, 422, 497, 503, 683) — states: false → true on loadProgress(), cleared to false once applied to newly created section. Gates restoring saved reading position across cache generation.
- [TOKEN] MarkdownReaderActivity::pagesUntilFullRefresh (line 571-577) — states: countdown from SETTINGS.getRefreshFrequency() down to <= 1. Gates triggering HalDisplay::HALF_REFRESH vs standard displayBuffer.
- [TOKEN] MarkdownReaderActivity::parseFailureSettingsSignature (line 291-295) — states: computed hash of typography/layout settings. Gates clearing cached parse failure when settings change.
- [NULLABLE] MarkdownReaderActivity::mdSection, htmlSection (line 377, 409, 460, 492, 802-803) — states: nullptr → allocated section. Gates on-demand section creation and cache invalidation.

### src/activities/reader/MarkdownReaderActivity.h
lines: 66   read: full
- [FLAGS] MarkdownReaderActivity::useAstRenderer, htmlReady, astReady (line 18, 20, 21) — states: uninitialized → AST mode or HTML fallback mode. Gates rendering path and table of contents heading lookups.
- [LATCH] MarkdownReaderActivity::hasSavedPage, savedPage (line 22, 23) — states: false → true on load. Gates applying saved page position when section is constructed.
- [TOKEN] MarkdownReaderActivity::pagesUntilFullRefresh (line 19) — refresh countdown gating full/half e-ink refresh.
- [TOKEN] MarkdownReaderActivity::parseFailureSettingsSignature (line 24) — hash of settings gating retry on parse failures.

### src/activities/reader/ProgressBytes.h
lines: 52   read: full
- none

### src/activities/reader/ProgressFile.h
lines: 64   read: full
- none

### src/activities/reader/QrDisplayActivity.cpp
lines: 45   read: full
- none

### src/activities/reader/QrDisplayActivity.h
lines: 20   read: full
- none

### src/activities/reader/ReaderActivity.cpp
lines: 103   read: full
- see src/activities/reader/ReaderActivity.h
- [SUSPECT] ReaderActivity::currentBookPath (line 46, 56, 62, 76) — assigned at L46, L56, L62, L76, but never read anywhere in repo (grep confirmed).

### src/activities/reader/ReaderActivity.h
lines: 34   read: full
- [SUSPECT] ReaderActivity::currentBookPath (line 13) — written at ReaderActivity.cpp:46, 56, 62, 76, never read anywhere in repo (grep confirmed).

### src/activities/reader/ReaderHeapRecoveryPolicy.h
lines: 35   read: full
- none

### src/activities/reader/ReaderInputPolicy.h
lines: 79   read: full
- [EDGE] PhysicalConfirmTracker::wasPressed (line 61) — states: false ↔ true. Set on press edge, cleared on release edge. Gates calculating releasedThisFrame and press start timestamp.
- [LATCH] PhysicalConfirmTracker::releasedThisFrame, consumed (line 63, 65) — states: false → true on release transition, consumed gates peekRelease() so a release event is processed once per frame.
- [TIMER] PhysicalConfirmTracker::pressStartMs, releaseDurationMs (line 62, 64) — timestamp recorded on press start and elapsed duration calculated on release. Gates classifying short vs long press.

### src/activities/reader/ReaderOptionsActivity.cpp
lines: 348   read: full
- see src/activities/reader/ReaderOptionsActivity.h
- [LATCH] ReaderOptionsActivity::readerSettingsChanged_ (line 125, 180, 213, 238, 248) — states: false → true on any option toggle. Transferred in ControlsOptionsResult at L272. Gates book re-indexing upon returning to reader.

### src/activities/reader/ReaderOptionsActivity.h
lines: 36   read: full
- [LATCH] ReaderOptionsActivity::readerSettingsChanged_ (line 16) — states: false → true. Set when a setting is modified. Gates whether reader re-indexes and re-renders on return.
- [NULLABLE] ReaderOptionsActivity::pageBuffer_ (line 17) — states: nullptr (full-screen settings) → non-null (half-screen preview overlay over previous page). Gates drawing preview layout vs full-screen list.

### src/activities/reader/ReaderOptionsMemoryPolicy.h
lines: 26   read: full
- none

### src/activities/reader/ReaderUtils.h
lines: 128   read: full
- [TOKEN] ReaderUtils::displayWithRefreshCycle, displayWithRefreshCycleAsync (line 81, 95) — states: countdown in pagesUntilFullRefresh down to <= 1. Gates triggering HalDisplay::HALF_REFRESH vs fast displayBuffer.
- [LOCAL-LOOP] ReaderUtils::renderAntiAliased (line 106-126) — multi-pass sequence: GRAYSCALE_LSB → copy LSB → GRAYSCALE_MSB → copy MSB → displayGrayBuffer → BW restore → post-render hook → cleanup.

### src/activities/reader/ReadingProfileActivity.cpp
lines: 144   read: full
- none

### src/activities/reader/ReadingProfileActivity.h
lines: 12   read: full
- none

### src/activities/reader/ReadingStatsAnalytics.cpp
lines: 169   read: full
- none

### src/activities/reader/ReadingStatsAnalytics.h
lines: 45   read: full
- none

### src/activities/reader/ReadingStatsStore.cpp
lines: 318   read: full
- see src/activities/reader/ReadingStatsStore.h
- [LATCH] ReadingStatsStore::loaded (line 260, 273, 301, 315) — states: false → true in loadFromFile()/reset(). Gates lazy disk loading in ensureLoaded().
- [LATCH] ReadingStatsStore::dirty (line 104, 165, 184, 200, 213, 220, 257, 288) — states: false ↔ true. Set on mutation, cleared on save. Gates saving to disk in saveToFile().
- [LATCH] ReadingStatsStore::activeSession (line 128, 173, 187) — states: false ↔ true. Set in beginSession(), cleared in endSession(). Gates noteActivity() tracking and deferred save timing.
- [TIMER] ReadingStatsStore::lastActivityMs, lastSaveMs (line 131, 138-145, 289) — timestamps for inactivity cutoff (MAX_READING_GAP_MS) and deferred disk saves (DEFERRED_SAVE_INTERVAL_MS).

### src/activities/reader/ReadingStatsStore.h
lines: 100   read: full
- [LATCH] ReadingStatsStore::loaded (line 61) — states: false → true. Gates reading JSON stats file from disk on demand.
- [LATCH] ReadingStatsStore::dirty (line 62) — states: false ↔ true. Gates deferred and exit file saves.
- [LATCH] ReadingStatsStore::activeSession (line 55) — states: false ↔ true. Gates tracking reading time accumulation.
- [TIMER] ReadingStatsStore::lastSaveMs, lastActivityMs, sessionStartMs (line 57, 58, 63) — timestamps gating MAX_READING_GAP_MS capping and deferred saving.
- [LATCH] ReadingSessionSnapshot::valid, counted (line 35, 39) — states: false ↔ true. Gates access to last reading session summary.

### src/activities/reader/SelectionCapturePolicy.cpp
lines: 42   read: full
- none

### src/activities/reader/SelectionCapturePolicy.h
lines: 34   read: full
- none

### src/activities/reader/SelectionModel.cpp
lines: 403   read: full
- see src/activities/reader/SelectionModel.h
- [LATCH] selection::Model::anchored (line 52, 58) — states: false ↔ true. Cleared by stepBack() at L59. Gates whether cursor move updates anchor or expands selection span.

### src/activities/reader/SelectionModel.h
lines: 109   read: full
- [LATCH] selection::Model::anchored (line 74) — states: false (unanchored navigation) ↔ true (anchored selection). Gates whether cursor movement also moves selection anchor or expands span.
- [TOKEN] selection::PageGenerationKey (line 26-58) — composite 20-field state snapshot key used for cache validation / invalidation across render setting changes.

### src/activities/reader/TocActivity.cpp
lines: 158   read: full
- none

### src/activities/reader/TocActivity.h
lines: 30   read: full
- none

### src/activities/reader/TxtReaderActivity.cpp
lines: 675   read: full
- see src/activities/reader/TxtReaderActivity.h
- [LATCH] TxtReaderActivity::initialized (line 156, 193, 389) — states: false → true. Set at L193 after computing viewport layout and page index. Gates lazy index loading/building.
- [TOKEN] TxtReaderActivity::pagesUntilFullRefresh (line 487) — states: countdown from SETTINGS.getRefreshFrequency() to <= 1. Gates triggering HalDisplay::HALF_REFRESH.
- [TOKEN] TxtReaderActivity::cached* (line 161-171, 597-615) — cached fontId, screenMargin, paragraphAlignment, orientedMargins used to detect settings changes and invalidate page index cache.

### src/activities/reader/TxtReaderActivity.h
lines: 81   read: full
- [LATCH] TxtReaderActivity::initialized (line 41) — states: false → true. Gates initializing viewport and building page offsets index.
- [TOKEN] TxtReaderActivity::pagesUntilFullRefresh (line 34) — e-ink refresh countdown.
- [TOKEN] TxtReaderActivity::cached* (line 44-50) — cache validation tokens for page indexing.
- [SUSPECT] TxtReaderActivity::displayTaskHandle, exitTaskRequested, taskHasExited (line 29, 30, 31) — declared as FreeRTOS task lifecycle members, but never referenced or defined in TxtReaderActivity.cpp (grep confirmed).

### src/activities/reader/XtcReaderActivity.cpp
lines: 408   read: full
- see src/activities/reader/XtcReaderActivity.h
- [TOKEN] XtcReaderActivity::pagesUntilFullRefresh (line 291, 357) — countdown to full e-ink refresh.
- [LOCAL-LOOP] XtcReaderActivity::renderPage (line 282-332) — multi-pass 2-bit grayscale pipeline: Pass 1 (BW display with refresh) → Pass 2 (LSB dark gray) → Pass 3 (MSB light+dark gray) → displayGrayBuffer → Pass 4 (BW re-render restore) → cleanupGrayscaleWithFrameBuffer.
- [SUSPECT] XtcReaderActivity::renderInProgress (line 106) — read at L106, but never written anywhere in repo (grep confirmed).

### src/activities/reader/XtcReaderActivity.h
lines: 48   read: full
- [TOKEN] XtcReaderActivity::pagesUntilFullRefresh (line 28) — countdown to full refresh.
- [SUSPECT] XtcReaderActivity::renderInProgress (line 26) — read at XtcReaderActivity.cpp:106, never written anywhere in repo (grep confirmed).
- [SUSPECT] XtcReaderActivity::displayTaskHandle, exitTaskRequested, taskHasExited (line 23, 24, 25) — declared in header, never referenced or used in XtcReaderActivity.cpp (grep confirmed).

### src/activities/reader/XtcReaderChapterSelectionActivity.cpp
lines: 132   read: full
- none

### src/activities/reader/XtcReaderChapterSelectionActivity.h
lines: 25   read: full
- none

### src/activities/settings/ButtonRemapActivity.cpp
lines: 197   read: full
- see src/activities/settings/ButtonRemapActivity.h
- [TOKEN] ButtonRemapActivity::currentStep (line 23, 77-80) — states: 0 → 1 → 2 → 3 → 4. Incremented after each front button assignment; at 4, saves mapping and finishes.

### src/activities/settings/ButtonRemapActivity.h
lines: 33   read: full
- [TOKEN] ButtonRemapActivity::currentStep (line 20) — sequential step counter (0..kRoleCount) driving front-button remap wizard.

### src/activities/settings/ClearCacheActivity.cpp
lines: 101   read: full
- see src/activities/settings/ClearCacheActivity.h

### src/activities/settings/ClearCacheActivity.h
lines: 25   read: full
- [EXPLICIT] ClearCacheActivity::state (line 17, 19) — states: WARNING → CLEARING → SUCCESS / FAILED. Explicit enum driving cache clearance flow.

### src/activities/settings/ClockSyncActivity.cpp
lines: 168   read: full
- see src/activities/settings/ClockSyncActivity.h
- [LATCH] ClockSyncActivity::shouldTearDownWifiOnExit (line 31, 38) — states: false → true if WiFi was off on entry. Gates disconnecting WiFi and silentRestart() on exit.

### src/activities/settings/ClockSyncActivity.h
lines: 28   read: full
- [EXPLICIT] ClockSyncActivity::state (line 20, 21) — states: SYNCING → SUCCESS / NO_WIFI / FAILED. Explicit enum gating sync status and result rendering.
- [LATCH] ClockSyncActivity::shouldTearDownWifiOnExit (line 23) — states: false → true. Gates WiFi teardown and silent restart on exit.

### src/activities/settings/FactoryResetActivity.cpp
lines: 123   read: full
- see src/activities/settings/FactoryResetActivity.h
- [TIMER] FactoryResetActivity::restartAtMs (line 97, 111) — states: 0 → deadline (millis() + 1500). Set on SUCCESS; triggers ESP.restart() once elapsed.

### src/activities/settings/FactoryResetActivity.h
lines: 27   read: full
- [EXPLICIT] FactoryResetActivity::state (line 19, 21) — states: WARNING → RESETTING → SUCCESS / FAILED. Explicit enum controlling reset confirmation and execution.
- [TIMER] FactoryResetActivity::restartAtMs (line 23) — reboot timer after successful factory reset.

### src/activities/settings/FontDownloadActivity.cpp
lines: 693   read: full
- see src/activities/settings/FontDownloadActivity.h
- [LATCH] FontDownloadActivity::cancelRequested_ (line 347, 381, 387) — states: false → true on Back button press during download. Gates aborting download stream in HttpDownloader.
- [LATCH] FontDownloadActivity::hasRetryFamily_, needsManifestReload_ (line 200, 201, 209, 222, 234) — states: false ↔ true. Set when families list is purged to conserve RAM for TLS; gates re-fetching manifest on return to list or retrying failed font family.

### src/activities/settings/FontDownloadActivity.h
lines: 116   read: full
- [EXPLICIT] FontDownloadActivity::state_ (line 48-55, 73) — states: WIFI_SELECTION → LOADING_MANIFEST → FAMILY_LIST → DOWNLOADING → COMPLETE / ERROR. Explicit enum driving manifest loading, family browsing, and font installation.
- [LATCH] FontDownloadActivity::cancelRequested_ (line 90) — gates interrupting active HTTP font download.
- [LATCH] FontDownloadActivity::hasRetryFamily_, needsManifestReload_ (line 92, 93) — memory-management latches for lazy manifest reload and failed family retry.

### src/activities/settings/FontSelectionActivity.cpp
lines: 280   read: full
- see src/activities/settings/FontSelectionActivity.h
- [EDGE] FontSelectionActivity::previewFontIndex_, selectedIndex_ (line 124-148) — states: previewFontIndex_ != selectedIndex_ (first Confirm loads preview) → previewFontIndex_ == selectedIndex_ (second Confirm commits selection and exits). Two-phase confirmation machine.

### src/activities/settings/FontSelectionActivity.h
lines: 47   read: full
- [EDGE] FontSelectionActivity::previewFontIndex_, selectedIndex_ (line 37, 38) — states: unaligned (preview required) → aligned (selection confirmed). Gates whether Confirm button triggers preview render vs permanent selection.

### src/activities/settings/KOReaderAuthActivity.cpp
lines: 169   read: full
- see src/activities/settings/KOReaderAuthActivity.h
- [HANDSHAKE] KOReaderAuthActivity::authTaskHandle, authTaskExited (line 44, 48, 84, 91, 108-117) — states: nullptr/false → Task running / false → authTaskExited=true before vTaskDelete. onExit() waits for authTaskExited before destroying activity instance.

### src/activities/settings/KOReaderAuthActivity.h
lines: 39   read: full
- [EXPLICIT] KOReaderAuthActivity::state (line 26, 28) — states: WIFI_SELECTION → AUTHENTICATING → SUCCESS / FAILED. Explicit enum driving credential verification flow.
- [HANDSHAKE] KOReaderAuthActivity::authTaskHandle, authTaskExited (line 34, 35) — cross-task lifecycle handshake gating safe activity destruction.

### src/activities/settings/KOReaderSettingsActivity.cpp
lines: 230   read: full
- none

### src/activities/settings/KOReaderSettingsActivity.h
lines: 23   read: full
- none

### src/activities/settings/LanguageSelectActivity.cpp
lines: 111   read: full
- none

### src/activities/settings/LanguageSelectActivity.h
lines: 37   read: full
- none

### src/activities/settings/OpdsServerListActivity.cpp
lines: 141   read: full
- none

### src/activities/settings/OpdsServerListActivity.h
lines: 39   read: full
- none

### src/activities/settings/OpdsSettingsActivity.cpp
lines: 426   read: full
- see src/activities/settings/OpdsSettingsActivity.h
- [LATCH] OpdsSettingsActivity::isNewServer (line 52, 107-110) — states: true (creating new server) → false (promoted to existing after first save). Gates available menu actions and whether subsequent saves append or update.

### src/activities/settings/OpdsSettingsActivity.h
lines: 39   read: full
- [LATCH] OpdsSettingsActivity::isNewServer (line 30) — states: true (new server) → false (existing server). Gates add vs edit flow and menu action list.

### src/activities/settings/OtaUpdateActivity.cpp
lines: 482   read: full
- see src/activities/settings/OtaUpdateActivity.h
- [HANDSHAKE] OtaUpdateActivity::otaWorkerTaskHandle, workerCmd, workerExitRequested, workerHasExited (line 33-36, 40-44, 122, 150, 179, 190-202) — FreeRTOS worker command mailbox: workerCmd set to LOAD_CATALOG / CHECK_UPDATE / INSTALL_UPDATE, signalled via xTaskNotify; onExit signals workerExitRequested and awaits workerHasExited.
- [TIMER] OtaUpdateActivity::restartAtMs (line 389, 478) — reboot deadline set on FINISHED state; triggers ESP.restart() after delay.
- [TOKEN] OtaUpdateActivity::lastUpdaterPercentage (line 214-218) — change detection token gating 2% interval progress redraws.

### src/activities/settings/OtaUpdateActivity.h
lines: 64   read: full
- [EXPLICIT] OtaUpdateActivity::state (line 12-23, 30) — states: WIFI_SELECTION → LOADING_FEATURE_STORE / SELECTING_FEATURE_STORE_BUNDLE / CHECKING_FOR_UPDATE → WAITING_CONFIRMATION → UPDATE_IN_PROGRESS → NO_UPDATE / FAILED / FINISHED / SHUTTING_DOWN. Explicit enum driving OTA state transitions.
- [HANDSHAKE] OtaUpdateActivity::otaWorkerTaskHandle, workerExitRequested, workerHasExited, workerCmd (line 42-45) — FreeRTOS background worker command dispatch and cooperative shutdown handshake.
- [TIMER] OtaUpdateActivity::restartAtMs (line 35) — reboot timer after installation.
- [LATCH] OtaUpdateActivity::usingFeatureStore (line 34) — gates feature store bundle vs release channel update.

### src/activities/settings/RecoveryMenuActivity.cpp
lines: 113   read: full
- none

### src/activities/settings/RecoveryMenuActivity.h
lines: 49   read: full
- none

### src/activities/settings/ResetSettingsActivity.cpp
lines: 91   read: full
- see src/activities/settings/ResetSettingsActivity.h

### src/activities/settings/ResetSettingsActivity.h
lines: 23   read: full
- [EXPLICIT] ResetSettingsActivity::state (line 17, 19) — states: WARNING → RESETTING → SUCCESS / FAILED. Explicit enum driving settings reset confirmation and execution.

### src/activities/settings/ScreenCleanActivity.cpp
lines: 198   read: full
- see src/activities/settings/ScreenCleanActivity.h
- [LATCH] ScreenCleanActivity::cleaning (line 31, 54, 62, 126) — states: false (menu view) ↔ true (active cleaning cycle). Gates loop progression through test pattern sequence and prevents sleep.
- [TOKEN] ScreenCleanActivity::stageIndex (line 53, 136-139) — states: 0 .. stageCount(). Increments after each pattern hold; triggers finishCleaning(true) when sequence completes.
- [TIMER] ScreenCleanActivity::lastStageRenderedAt (line 132, 173) — timestamp gating stage transition after STAGE_HOLD_MS (450ms).
- [LATCH] ScreenCleanActivity::darkModeSaved, savedDarkMode (line 43-47, 55-57, 64) — preserves dark mode across cleaning run, restored upon exit or finish.

### src/activities/settings/ScreenCleanActivity.h
lines: 38   read: full
- [LATCH] ScreenCleanActivity::cleaning (line 14) — states: false ↔ true. Gates pattern sequence execution and sleep prevention.
- [TOKEN] ScreenCleanActivity::stageIndex (line 19) — sequence stage index for pattern cycling.
- [TIMER] ScreenCleanActivity::lastStageRenderedAt (line 20) — pattern hold duration timer.
- [LATCH] ScreenCleanActivity::darkModeSaved, savedDarkMode (line 16, 17) — state preservation latch for display dark mode.
- [LATCH] ScreenCleanActivity::completed (line 15) — completion popup latch.

### src/activities/settings/SdFirmwareUpdateActivity.cpp
lines: 267   read: full
- see src/activities/settings/SdFirmwareUpdateActivity.h
- [TOKEN] SdFirmwareUpdateActivity::lastRenderedPercent (line 147, 224-228) — throttle token gating progress bar redraws to 1% changes.

### src/activities/settings/SdFirmwareUpdateActivity.h
lines: 56   read: full
- [EXPLICIT] SdFirmwareUpdateActivity::state (line 22-29, 41) — states: State::PICKING → State::VALIDATING → State::CONFIRMING → State::UPDATING → State::SUCCESS / State::FAILED. Explicit enum driving SD flash workflow.
- [TOKEN] SdFirmwareUpdateActivity::lastRenderedPercent (line 47) — redraw throttling token.
- [LATCH] SdFirmwareUpdateActivity::recoveryMode (line 42) — boot recovery mode latch gating cancellation and exit behavior.

### src/activities/settings/SettingsActivity.cpp
lines: 1027   read: full
- see src/activities/settings/SettingsActivity.h
- [EDGE] SettingsActivity::selectedSettingIndex (line 481-489, 493-496, 537) — states: 0 (tab bar focused) ↔ 1..settingsCount (setting list focused). Determines whether Confirm button cycles categories or toggles selected setting.

### src/activities/settings/SettingsActivity.h
lines: 45   read: full
- [EDGE] SettingsActivity::selectedSettingIndex (line 14) — states: 0 (category tab focus) ↔ >0 (setting item focus). Gates Confirm button action dispatch.

### src/activities/settings/SettingsTopics.h
lines: 75   read: full
- none

### src/activities/settings/StatusBarSettingsActivity.cpp
lines: 223   read: full
- none

### src/activities/settings/StatusBarSettingsActivity.h
lines: 31   read: full
- none

### src/activities/settings/TerminusSettingsActivity.cpp
lines: 152   read: full
- none

### src/activities/settings/TerminusSettingsActivity.h
lines: 34   read: full
- none

### src/activities/settings/ValidateSleepImagesActivity.cpp
lines: 82   read: full
- see src/activities/settings/ValidateSleepImagesActivity.h
- [LATCH] ValidateSleepImagesActivity::scanStarted (line 18, 66-68) — states: false → true. Set upon initiating sleep image scan to prevent repeat execution in loop().

### src/activities/settings/ValidateSleepImagesActivity.h
lines: 28   read: full
- [EXPLICIT] ValidateSleepImagesActivity::state (line 18, 20) — states: SCANNING → DONE. Explicit enum for image validation flow.
- [LATCH] ValidateSleepImagesActivity::scanStarted (line 21) — states: false → true. Gates one-shot execution of the image validation routine.
### src/activities/todo/DayDetailActivity.cpp
lines: 634   read: full
- see src/activities/todo/DayDetailActivity.h
- [LATCH] DayDetailActivity::priorityAdjustLatched (lines 97, 442, 447, 461, 473-486) — states: false ↔ true. Set when pressing Right on a task row; cleared on Up/Down or Confirm navigation. Gates whether Left/Right arrows cycle priority vs navigating days.
- [LATCH] DayDetailActivity::skipInitialInput (lines 64, 412-421) — states: true → false once buttons released. Gates ignoring initial presses on activity entry.
- [STATE_VARIABLE] DayDetailActivity::isNewTaskPlaceholder (lines 98, 433-436, 552, 575) — states: false ↔ true. Tracks provisional entry row appended awaiting edit completion or cancellation.

### src/activities/todo/DayDetailActivity.h
lines: 71   read: full
- [LATCH] DayDetailActivity::priorityAdjustLatched (line 43) — states: false ↔ true. Latch enabling task priority modification mode via Left/Right arrows.
- [LATCH] DayDetailActivity::skipInitialInput (line 42) — states: true → false. Entrance latch to prevent processing launch key presses.
- [STATE_VARIABLE] DayDetailActivity::isNewTaskPlaceholder (line 41) — states: false ↔ true. Tracks placeholder task creation state.

### src/activities/todo/DayIndexActivity.cpp
lines: 253   read: full
- see src/activities/todo/DayIndexActivity.h
- [LATCH] DayIndexActivity::skipInitialInput (lines 60, 153-162) — states: true → false once buttons released. Gates ignoring initial button release on entry.

### src/activities/todo/DayIndexActivity.h
lines: 38   read: full
- [LATCH] DayIndexActivity::skipInitialInput (line 32) — states: true → false. Entrance latch to prevent processing launch key presses.

### src/activities/todo/TodoInspectorSubactivity.cpp
lines: 148   read: full
- none

### src/activities/todo/TodoInspectorSubactivity.h
lines: 39   read: full
- none

### src/activities/todo/TodoItem.h
lines: 19   read: full
- none

### src/activities/todo/TodoPlannerStorage.cpp
lines: 471   read: full
- none

### src/activities/todo/TodoPlannerStorage.h
lines: 59   read: full
- none

### src/activities/util/BmpViewerActivity.cpp
lines: 251   read: full
- none

### src/activities/util/BmpViewerActivity.h
lines: 23   read: full
- none

### src/activities/util/ClaudeBridgeActivity.cpp
lines: 184   read: full
- see src/activities/util/ClaudeBridgeActivity.h
- [MULTI_STEP] ClaudeBridgeActivity question progression (lines 57-77, 79-119) — states: Idle (waiting for pending question) → Active Question (answering current question in multi-question prompt) → Completed (submitting all answers to bridge and returning to idle).
- [STATE_VARIABLE] ClaudeBridgeActivity::current (lines 35-40, 42-47, 50-55, 74-76, 79-91) — states: empty (id=="", waiting/idle screen) vs active (displaying question and options wizard).

### src/activities/util/ClaudeBridgeActivity.h
lines: 43   read: full
- [MULTI_STEP] ClaudeBridgeActivity question wizard (lines 32-35) — multi-step progression through current.questions.
- [STATE_VARIABLE] ClaudeBridgeActivity::current (line 32) — states: empty vs loaded PendingRequest.

### src/activities/util/ConfirmationActivity.cpp
lines: 73   read: full
- none

### src/activities/util/ConfirmationActivity.h
lines: 29   read: full
- none

### src/activities/util/ExtrasActivity.cpp
lines: 80   read: full
- none

### src/activities/util/ExtrasActivity.h
lines: 27   read: full
- none

### src/activities/util/FullScreenMessageActivity.cpp
lines: 38   read: full
- none

### src/activities/util/FullScreenMessageActivity.h
lines: 29   read: full
- none

### src/activities/util/IntervalSelectionActivity.cpp
lines: 104   read: full
- see src/activities/util/IntervalSelectionActivity.h
- [LATCH] IntervalSelectionActivity::ignoreConfirmRelease (lines 30-38) — states: true → false. Latch to drop leftover Confirm button release on activity entry.

### src/activities/util/IntervalSelectionActivity.h
lines: 53   read: full
- [LATCH] IntervalSelectionActivity::ignoreConfirmRelease (line 48) — states: true → false. Latch dropped upon first Confirm release or when Confirm is not pressed.
- [SUSPECT] IntervalSelectionActivity::allowPowerAsConfirm (lines 28, 35, 47) — field initialized from constructor, exposed by getter allowPowerAsConfirmInReaderMode(), but neither field nor getter is ever read anywhere in codebase.

### src/activities/util/KeyboardEntryActivity.cpp
lines: 957   read: full
- [MODE] KeyboardEntryActivity::inputMode (lines 65-80, 248-281, 456-461, 863-886) — states: InputMode::Remote (phone/web QR entry) vs InputMode::Local (on-device keyboard). Switched via Confirm or fallback.
- [MODE] KeyboardEntryActivity::cursorMode (lines 47, 285-297, 319-325, 350, 357-367, 370, 384-392, 395-403, 437, 562-575, 596-602) — states: false (key typing mode) ↔ true (text navigation / block cursor editing mode). Toggled via long-press Up / press Down.
- [MODE] KeyboardEntryActivity::symMode (lines 45, 107, 117, 160, 174, 190, 679, 697, 737) — states: false (abc layout) ↔ true (symbol layout). Toggled by Mode key.
- [MODE] KeyboardEntryActivity::urlMode (lines 46, 93, 98, 159, 166-173, 188-195, 221-229, 731-735, 742, 749-754) — states: false ↔ true (URL snippets shortcut grid). Toggled by URL key when in URL input mode.
- [MODE] KeyboardEntryActivity::shiftState (lines 50, 113, 161, 705, 761, 784, 828) — states: 0 (lowercase/primary) ↔ 1 (uppercase/secondary). Toggled by Shift key.
- [MODE] KeyboardEntryActivity::togglePos (lines 48, 320, 358-361, 370, 384-392, 399, 437-440, 620-627) — states: false (cursor in text line) ↔ true (cursor on [abc]/[***] password show/hide toggle). Toggled via long-press Right in cursorMode.
- [STATE_VARIABLE] KeyboardEntryActivity::passwordVisible (lines 49, 321, 438, 477-495, 616-628) — states: false (masked with '*') ↔ true (plain text). Toggled on Confirm when togglePos is true; reset on exiting cursorMode.
- [STATE_VARIABLE] KeyboardEntryActivity::hintVisible (lines 54, 156, 165, 186, 202, 213, 223, 232, 294, 323, 449-452, 630-653) — states: false ↔ true. Set on repeated delete or entering cursorMode; cleared after 4s timeout or on key press.
- [LATCH] KeyboardEntryActivity::confirmHeld / confirmLongHandled (lines 86-87, 408-443) — states: false → true on press → long-press action handled (>1500ms clear all on Del; >500ms alt char) → false on release.
- [LATCH] KeyboardEntryActivity::upHeld / upLongHandled (lines 92-93, 285-315) — states: false → true on press → long-press action handled (>500ms enter cursorMode) → false on release.
- [LATCH] KeyboardEntryActivity::downHeld / downLongHandled (lines 94-95, 317-347) — states: false → true on press → false on release (downLongHandled set when exiting cursorMode).
- [LATCH] KeyboardEntryActivity::rightHeld / rightLongHandled (lines 96-97, 369-406) — states: false → true on press → long-press handled (>500ms enters togglePos in cursorMode for password) → false on release.

### src/activities/util/KeyboardEntryActivity.h
lines: 262   read: full
- [EXPLICIT] KeyboardEntryActivity::inputMode (line 70) — enum class InputMode { Remote, Local }. Initialized to Local/Remote in ctor/onEnter(), toggled via switchToLocalInput() on Confirm press. Gates remote network keyboard input vs on-screen keyboard interaction.
- [FLAGS] KeyboardEntryActivity::shiftState, symMode, urlMode (line 84, 85, 101) — states: ABC lowercase/uppercase (shiftState 0/1) vs Symbol mode (symMode) vs URL snippet mode (urlMode). Toggled via Shift / Mode buttons. Gates character selection and layout display.
- [LATCH] KeyboardEntryActivity::confirmHeld, confirmLongHandled (line 86, 87) — states: false ↔ true. Set on Confirm button press, cleared on release. Gates long-press repeat and mode toggles.
- [FLAGS] KeyboardEntryActivity::cursorMode, togglePos, cursorPos, savedCursorPos (line 89-91, 98) — states: text entry mode (cursorMode false) vs cursor positioning mode (cursorMode true) with password toggle cursor (togglePos). Set on long-press Up, toggled with Right. Gates character typing vs cursor movement.
- [LATCH] KeyboardEntryActivity::upHeld, upLongHandled, downHeld, downLongHandled, rightHeld, rightLongHandled, rightStartCursorPos (line 92-99) — states: false ↔ true. Set on button press, cleared on release. Gates direction repeat and cursor acceleration.
- [TIMER] KeyboardEntryActivity::hintVisible, hintShowTime (line 107, 108) — states: false ↔ true. Set when repeated deletes trigger shortcut hint, cleared after duration expires. Gates displaying delete-all hint banner.
- [LATCH] KeyboardEntryActivity::passwordVisible (line 63) — states: false ↔ true. Toggled on password visibility toggle. Gates showing plain text vs masked asterisks.
- [NULLABLE] KeyboardEntryActivity::remoteNetworkSession (line 72) — states: nullptr ↔ active RemoteKeyboardNetworkSession. Allocated in onEnter() when remote input is enabled, reset in endRemoteSession(). Gates remote input event polling.
- [TIMER] KeyboardEntryActivity::lastRemoteRefreshAt (line 73) — timestamp gating periodic display refresh during remote keyboard input sessions.

### src/activities/util/ListPickerActivity.cpp
lines: 74   read: full
- none

### src/activities/util/ListPickerActivity.h
lines: 30   read: full
- none

### src/activities/util/LuaActivity.cpp
lines: 75   read: full
- see src/activities/util/LuaActivity.h

### src/activities/util/LuaActivity.h
lines: 29   read: full
- [ONE-WAY] LuaActivity::scriptLoaded (line 23) — states: false → true. Reset at L24 onEnter(), set at LuaActivity.cpp:46/49 in loop() after plugin loading. Gates one-time loading of Lua script and invocation of init().
- [LATCH] LuaActivity::inputReady (line 24) — states: false → true. Reset at L25 onEnter(), set at LuaActivity.cpp:58 once all buttons are released. Gates handing control and calling Lua draw() to prevent launch keypress bleed.

### src/activities/util/PluginListActivity.cpp
lines: 139   read: full
- none

### src/activities/util/PluginListActivity.h
lines: 34   read: full
- none

### src/components/OptionPopup.h
lines: 125   read: full
- [LATCH] OptionPopup::active (line 118) — states: false ↔ true. Set in show(), cleared in handleInput() on Confirm/Back release. Gates input handling and rendering of popup overlay.
- [HANDSHAKE] OptionPopup::inputReady (line 119) — states: false → true. Cleared in show() on main task, set in processRender() on render task after display completes. Gates handleInput() from accepting input before initial render.
- [EDGE] OptionPopup::ignoreConfirmRelease (line 120) — states: false ↔ true. Set true in show(), cleared when Confirm button is observed unpressed in handleInput(). Consumes opening button release edge so popup does not dismiss instantly.

### src/components/ScreenComponents.cpp
lines: 155   read: full
- none

### src/components/ScreenComponents.h
lines: 25   read: full
- none

### src/components/TabStrip.cpp
lines: 42   read: full
- none

### src/components/TabStrip.h
lines: 17   read: full
- none

### src/components/UITheme.cpp
lines: 230   read: full
- see src/components/UITheme.h

### src/components/UITheme.h
lines: 46   read: full
- [NULLABLE] UITheme::currentTheme, currentMetrics (line 40, 42) — states: pointers to active BaseTheme subclass and ThemeMetrics instance. Instantiated in UITheme() and re-assigned in setTheme() / reload(). Gates all polymorphic theme drawing and layout metrics across activities.

### src/components/icons/book.h
lines: 12   read: GENERATED-DATA
- none

### src/components/icons/book24.h
lines: 9   read: GENERATED-DATA
- none

### src/components/icons/bookmark.h
lines: 17   read: GENERATED-DATA
- none

### src/components/icons/calendar.h
lines: 150   read: GENERATED-DATA
- none

### src/components/icons/calendar24.h
lines: 95   read: GENERATED-DATA
- none

### src/components/icons/cover.h
lines: 12   read: GENERATED-DATA
- none

### src/components/icons/file24.h
lines: 9   read: GENERATED-DATA
- none

### src/components/icons/folder.h
lines: 12   read: GENERATED-DATA
- none

### src/components/icons/folder24.h
lines: 9   read: GENERATED-DATA
- none

### src/components/icons/hotspot.h
lines: 12   read: GENERATED-DATA
- none

### src/components/icons/image24.h
lines: 9   read: GENERATED-DATA
- none

### src/components/icons/library.h
lines: 12   read: GENERATED-DATA
- none

### src/components/icons/recent.h
lines: 12   read: GENERATED-DATA
- none

### src/components/icons/settings2.h
lines: 12   read: GENERATED-DATA
- none

### src/components/icons/text24.h
lines: 9   read: GENERATED-DATA
- none

### src/components/icons/transfer.h
lines: 12   read: GENERATED-DATA
- none

### src/components/icons/wifi.h
lines: 12   read: GENERATED-DATA
- none

### src/components/themes/BaseTheme.cpp
lines: 968   read: full
- none

### src/components/themes/BaseTheme.h
lines: 318   read: full
- none

### src/components/themes/ThemeIcons.cpp
lines: 121   read: full
- none

### src/components/themes/ThemeIcons.h
lines: 38   read: full
- none

### src/components/themes/flow/FlowTheme.cpp
lines: 398   read: full
- none

### src/components/themes/flow/FlowTheme.h
lines: 52   read: full
- none

### src/components/themes/lyra/ForkDriftTheme.cpp
lines: 237   read: full
- none

### src/components/themes/lyra/ForkDriftTheme.h
lines: 68   read: full
- none

### src/components/themes/lyra/Lyra3CoversTheme.cpp
lines: 126   read: full
- none

### src/components/themes/lyra/Lyra3CoversTheme.h
lines: 26   read: full
- none

### src/components/themes/lyra/LyraCarouselTheme.cpp
lines: 572   read: full
- [EDGE] lastCarouselSelectorIndex (line 122) — states: -1 → selector index. Updated at L183 (setPreRenderIndex) and L400; compared at L267. Detects active carousel index change to invalidate cover rendered buffer cache (coverRendered = false, coverBufferStored = false).
- [NULLABLE] lastCenterCoverRect, cachedCenterCoverRects (line 123, 124) — states: empty rect {0,0,0,0} → populated. Cached cover geometry allowing border and progress overlays to be drawn without re-computing or re-rendering center cover.

### src/components/themes/lyra/LyraCarouselTheme.h
lines: 92   read: full
- see src/components/themes/lyra/LyraCarouselTheme.cpp

### src/components/themes/lyra/LyraTheme.cpp
lines: 670   read: full
- none

### src/components/themes/lyra/LyraTheme.h
lines: 127   read: full
- none

### src/components/themes/minimal/MinimalTheme.cpp
lines: 493   read: full
- [ONE-WAY] MinimalTheme::selectedQuoteIndex::initialized, index (line 111, 112) — states: false → true. Initialized on first call by pseudorandom selection based on millis() modulo quote count. Picks random quote to show when no books exist.
- [LATCH] homeButtonHintSelection (line 59) — states: -1 ↔ button index (0..3). Set at L352 in MinimalTheme::setHomeButtonHintSelection(), consumed and reset to -1 at L372 in drawButtonHints(). One-shot latch highlighting the active home button hint for a single render frame.

### src/components/themes/minimal/MinimalTheme.h
lines: 52   read: full
- see src/components/themes/minimal/MinimalTheme.cpp

### src/components/themes/pokemon/PokemonPartyTheme.cpp
lines: 567   read: full
- none

### src/components/themes/pokemon/PokemonPartyTheme.h
lines: 46   read: full
- none

### src/components/themes/terminal/TerminalTheme.cpp
lines: 272   read: full
- none

### src/components/themes/terminal/TerminalTheme.h
lines: 47   read: full
- none

### src/core/CoreBootstrap.cpp
lines: 96   read: full
- see src/core/CoreBootstrap.h
- [ONE-WAY] gFeatureRegistrationsInitialized (line 36) — states: false → true. Set at L72 in registerFeatureModules(). Gates one-time registration of all feature modules.

### src/core/CoreBootstrap.h
lines: 19   read: full
- [ONE-WAY] FeatureSystemStatus::initialized (line 8) — states: false → true. Set at CoreBootstrap.cpp:79 in initializeFeatureSystem(). Gates feature system ready state.
- [ONE-WAY] FeatureSystemStatus::dependencyGraphValid (line 9) — states: false → true/false. Set at CoreBootstrap.cpp:81 from FeatureCatalog::validate(). Records feature graph validation result.

### src/core/OrientationManager.h
lines: 49   read: full
- none

### src/core/features/FeatureCatalog.cpp
lines: 301   read: full
- none

### src/core/features/FeatureCatalog.h
lines: 32   read: full
- none

### src/core/features/FeatureLifecycle.cpp
lines: 21   read: full
- none

### src/core/features/FeatureLifecycle.h
lines: 75   read: full
- none

### src/core/features/FeatureModules.cpp
lines: 549   read: full
- none

### src/core/features/FeatureModules.h
lines: 115   read: full
- none

### src/core/features/KoreaderOpdsBridge.cpp
lines: 84   read: full
- none

### src/core/features/KoreaderOpdsBridge.h
lines: 46   read: full
- none

### src/core/registries/HeapReclaimRegistry.h
lines: 79   read: full
- [NULLABLE] HeapReclaimRegistry::entries, count (line 75, 76) — states: empty (count 0) → populated (up to 4 entries). Populated via add() during startup/feature registration. Gates execution of registered cache eviction callbacks in releaseAll().

### src/core/registries/HomeActionRegistry.h
lines: 103   read: full
- [NULLABLE] HomeActionRegistry::entries, count (line 99, 100) — states: empty (count 0) → populated (up to 16 entries). Appended via add() during startup registration. Gates dispatching dynamic Home actions and activity factory creation.

### src/core/registries/LifecycleRegistry.h
lines: 145   read: full
- [NULLABLE] LifecycleRegistry::entries, count (line 141, 142) — states: empty (count 0) → populated (up to 16 entries). Appended via add() during startup feature registration. Gates dispatching lifecycle stage hooks (storage, settings, fonts, background server).

### src/core/registries/ReaderLoader.h
lines: 57   read: full
- none

### src/core/registries/ReaderRegistry.h
lines: 123   read: full
- [NULLABLE] ReaderRegistry::entries, count (line 119, 120) — states: empty (count 0) → populated (up to 16 entries). Appended via add() during startup feature registration. Gates format support lookup and reader Activity factory invocation in open().

### src/core/registries/SettingsActionRegistry.h
lines: 67   read: full
- [NULLABLE] SettingsActionRegistry::entries, count (line 63, 64) — states: empty (count 0) → populated (up to 24 entries). Appended via add() during startup feature registration. Gates settings action activity factory creation.

### src/core/registries/SyncServiceRegistry.h
lines: 72   read: full
- [ONE-WAY] SyncServiceRegistry::koreaderRegistered, koreaderApi (line 68, 69) — states: false → true. Set in setKoreaderApi() when KOReaderSync registers. Gates getKoreaderApi() returning the provider's API surface.

### src/core/registries/WebRouteRegistry.h
lines: 126   read: full
- [NULLABLE] WebRouteRegistry::entries, count (line 122, 123) — states: empty (count 0) → populated (up to 24 entries). Appended via add() during startup feature registration. Gates route dispatch and lookup for the embedded web servers.

### src/features/anki/Registration.cpp
lines: 314   read: full
- none

### src/features/anki/Registration.h
lines: 7   read: full
- none

### src/features/ble_page_turner/BlePageTurner.cpp
lines: 151   read: full
- [LATCH] deviceConnected (line 16) — states: false ↔ true. Set at L20 onConnect(), cleared at L25 onDisconnect() and L136 stop(). Gates sending key presses in sendKeyPress() and isConnected() query.
- [NULLABLE] hidDevice, inputCharacteristic, bleServer (line 13-15) — states: nullptr → allocated objects. Initialized in start(), freed and nulled in stop(). Gates sendKeyPress() notification and NimBLE stack lifetime.

### src/features/ble_page_turner/BlePageTurner.h
lines: 37   read: full
- see src/features/ble_page_turner/BlePageTurner.cpp

### src/features/ble_wifi_provisioning/Registration.cpp
lines: 10   read: full
- none

### src/features/ble_wifi_provisioning/Registration.h
lines: 7   read: full
- none

### src/features/calibre_sync/Registration.cpp
lines: 55   read: full
- none

### src/features/calibre_sync/Registration.h
lines: 7   read: full
- none

### src/features/claude_bridge/Registration.cpp
lines: 399   read: full
- [EXPLICIT] SlotState (line 37) — enum class SlotState : uint8_t { Empty, Pending, Answered }.
- [HANDSHAKE] slot, slot.state, slot.request, slot.answers, slot.createdAtMs (line 40-47) — states: Empty → Pending → Answered (or reset to Empty on TTL expiry or cancel). Protected by slotMutex across HTTP server requests and UI activity. Gates question dispatch from Claude Code to e-reader UI and answer polling.
- [TIMER] slot.createdAtMs (line 43, 81) — timestamp checked in expireSlotLocked() against kRequestTtlMs (5 min). Resets slot to Empty on timeout.
- [LATCH] activityAttached (line 48) — states: false ↔ true. Set at L326 attachActivity(), cleared at L331 detachActivity(). Gates HTTP handler rejecting incoming questions with 503 if UI activity is not open.

### src/features/claude_bridge/Registration.h
lines: 48   read: full
- see src/features/claude_bridge/Registration.cpp

### src/features/dark_mode/Registration.cpp
lines: 27   read: full
- none

### src/features/dark_mode/Registration.h
lines: 7   read: full
- none

### src/features/epub/CoverThumbBake.cpp
lines: 216   read: full
- [LATCH] failedMarker (SD file at failedMarkerPath, line 27, 98, 113, 124, 164) — states: absent ↔ present. Written before load/convert as crash guard; deleted on success. Gates bakeOutsideReader() skipping repeatedly-failing/corrupted EPUB covers at boot/arrival.
- [NULLABLE] kPendingPath (SD file /.crosspoint/pending_covers.txt, line 31, 33-79, 186, 197) — states: empty/absent ↔ list of pending book paths. Saved when inline baking was skipped due to low heap. Read and drained during catchUpAtBoot().

### src/features/epub/CoverThumbBake.h
lines: 36   read: full
- see src/features/epub/CoverThumbBake.cpp

### src/features/epub/Registration.cpp
lines: 97   read: full
- none

### src/features/epub/Registration.h
lines: 7   read: full
- none

### src/features/focus_reading/Registration.cpp
lines: 10   read: full
- none

### src/features/focus_reading/Registration.h
lines: 5   read: full
- none

### src/features/koreader_sync/Registration.cpp
lines: 255   read: full
- [HANDSHAKE] pushTaskRunning (line 50) — states: false ↔ true. Set at L77 before xTaskCreate, cleared at L57 by pushTask or L79 on creation failure. Gates backgroundStartupDeferred() holding down the web server while pushTask runs.
- [TIMER] pushDeferDeadlineMs (line 51) — deadline set at L83 (millis() + PUSH_WAIT_CAP_MS), checked at L90 in backgroundStartupDeferred(). Caps how long web server startup can be deferred by a running push task (15s).
- [TIMER] lastPushAttemptMs, pushAttempted (line 52, 53) — rate-limiting state for queued KOSync push attempts; checked at L63 and updated at L66, 67 in onBackgroundNetworkReady().

### src/features/koreader_sync/Registration.h
lines: 7   read: full
- see src/features/koreader_sync/Registration.cpp

### src/features/lua_plugins/Registration.cpp
lines: 56   read: full
- none

### src/features/lua_plugins/Registration.h
lines: 7   read: full
- none

### src/features/lyra_theme/Registration.cpp
lines: 10   read: full
- none

### src/features/lyra_theme/Registration.h
lines: 7   read: full
- none

### src/features/markdown/Registration.cpp
lines: 56   read: full
- none

### src/features/markdown/Registration.h
lines: 7   read: full
- none

### src/features/minimal_theme/Registration.cpp
lines: 10   read: full
- none

### src/features/minimal_theme/Registration.h
lines: 5   read: full
- none

### src/features/ota_updates/Registration.cpp
lines: 105   read: full
- none

### src/features/ota_updates/Registration.h
lines: 7   read: full
- none

### src/features/pokemon_party/Registration.cpp
lines: 277   read: full
- none

### src/features/pokemon_party/Registration.h
lines: 7   read: full
- none

### src/features/remote_keyboard_input/Registration.cpp
lines: 119   read: full
- none

### src/features/remote_keyboard_input/Registration.h
lines: 7   read: full
- none

### src/features/sd_web_plugins/Registration.cpp
lines: 523   read: full
- none

### src/features/sd_web_plugins/Registration.h
lines: 7   read: full
- none

### src/features/status_overlay/Layout.h
lines: 33   read: full
- none

### src/features/status_overlay/ReaderContext.h
lines: 32   read: full
- [LATCH] ReaderContext::active (line 11) — states: false ↔ true. Set when a reader activity is active/publishing reading context; cleared in clear() when exiting reader. Gates status bar drawing reader-specific metrics (progress, chapter, title, book progress bar) vs system status (time, battery, WiFi).
- [LATCH] ReaderContext::pageBookmarked (line 12) — states: false ↔ true. Set per page. Gates bookmark ribbon icon rendering in the status overlay.

### src/features/status_overlay/Registration.cpp
lines: 272   read: full
- see src/features/status_overlay/ReaderContext.h

### src/features/status_overlay/Registration.h
lines: 7   read: full
- none

### src/features/terminus_sleep/RefreshEvidence.cpp
lines: 221   read: full
- see src/features/terminus_sleep/RefreshEvidence.h

### src/features/terminus_sleep/RefreshEvidence.h
lines: 77   read: full
- [TOKEN] RefreshEvidence::verificationTargetCompletedCycleCount (line 20) — states: 0 (unarmed) → target completed count (completedCycleCount + additionalCycles). Armed in armRefreshVerification(), tested and cleared in consumeVerificationRendezvous(). Gates whether an automated test rendezvous wakes into awake boot rather than returning to deep sleep.
- [LATCH] RefreshEvidence::lastCycleComplete (line 23) — states: false (cycle in progress) ↔ true (cycle completed). Reset in beginRefreshCycle(), set in completeRefreshCycle(). Diagnostic status latch persisting across deep sleep cycles on SD.

### src/features/terminus_sleep/Registration.cpp
lines: 906   read: full
- [HANDSHAKE] fetchTaskRunning, fetchTaskResult (line 463, 464) — states: false ↔ true. Set when terminusFetchTask is spawned, cleared when it finishes. Handshake across fetch task and main loop.
- [TIMER] fetchTaskRetryAfterMs (line 465, 470, 485) — backoff timer set on fetch failure (millis() + kFailureRetryIntervalS * 1000). Checked via fetchTaskRetryActive(). Gates startFetchTask().
- [LATCH] forcedFetchRequested (line 466) — states: false ↔ true. Set when UI or API requests a refresh; cleared when fetch task consumes it.
- [TIMER] fetchDeferDeadlineMs (line 467, 620) — deadline (millis() + cap) capping how long web server startup can be deferred by Terminus fetch.
- [TIMER] trmnlLastAttemptEpoch, trmnlLastAttemptMs, trmnlHaveAttempted (line 56-61) — tracks last fetch timestamp (both wall clock epoch and millis) to gate periodic refresh in terminusFetchDue().
- [EXPLICIT] fetchStage (line 67) — string literal tracking active fetch phase ("idle", "connecting", "manifest", "downloading", "done", "error").

### src/features/terminus_sleep/Registration.h
lines: 43   read: full
- see src/features/terminus_sleep/Registration.cpp

### src/features/terminus_sleep/TrmnlViewActivity.cpp
lines: 391   read: full
- see src/features/terminus_sleep/TrmnlViewActivity.h

### src/features/terminus_sleep/TrmnlViewActivity.h
lines: 105   read: full
- [EXPLICIT] TrmnlViewActivity::status (line 69) — enum class Status : uint8_t { Showing, Empty, Refreshing, RefreshFailed, NoWifi }. Drives UI rendering and charging tick behavior.
- [LATCH] TrmnlViewActivity::refreshPending (line 72) — states: false ↔ true. Set at TrmnlViewActivity.cpp:229 when user initiates refresh; cleared at L216 in loop() to perform blocking fetch after progress screen paints.
- [LATCH] TrmnlViewActivity::repackPending (line 74) — states: false ↔ true. Set at TrmnlViewActivity.cpp:103 and L260 when source image changes; cleared at L360 in render() after prepareRenderable().
- [TIMER] TrmnlViewActivity::chargingRetryAtMs (line 80) — backoff timestamp set at TrmnlViewActivity.cpp:197 when WiFi connection fails in charging mode. Checked at L183.
- [NULLABLE] TrmnlViewActivity::cachedPath, renderPath (line 64, 68) — source and intermediate BMP paths gating dashboard decoding and display.

### src/features/todo_planner/Registration.cpp
lines: 66   read: full
- none

### src/features/todo_planner/Registration.h
lines: 7   read: full
- none

### src/features/txt/Registration.cpp
lines: 48   read: full
- none

### src/features/txt/Registration.h
lines: 7   read: full
- none

### src/features/visual_cover_picker/Registration.cpp
lines: 10   read: full
- none

### src/features/visual_cover_picker/Registration.h
lines: 7   read: full
- none

### src/features/web_pokemon_party/Registration.cpp
lines: 41   read: full
- none

### src/features/web_pokemon_party/Registration.h
lines: 7   read: full
- none

### src/features/web_pokemon_wallpaper/Registration.cpp
lines: 41   read: full
- none

### src/features/web_pokemon_wallpaper/Registration.h
lines: 7   read: full
- none

### src/features/web_wallpaper/Registration.cpp
lines: 41   read: full
- none

### src/features/web_wallpaper/Registration.h
lines: 7   read: full
- none

### src/features/web_wifi_setup/Registration.cpp
lines: 163   read: full
- [LATCH] scanActive (line 27) — states: false ↔ true. Set at L61 when asynchronous scan is started; cleared at L30 on completion or L56 on scan failure. Gates initiating a new scan vs returning an error response while scan was active.

### src/features/web_wifi_setup/Registration.h
lines: 7   read: full
- see src/features/web_wifi_setup/Registration.cpp

### src/features/xtc/Registration.cpp
lines: 62   read: full
- none

### src/features/xtc/Registration.h
lines: 7   read: full
- none

### src/fontIds.h
lines: 62   read: full
- none

### src/images/LoadingIcon.h
lines: 24   read: GENERATED-DATA
- none

### src/images/Logo120.h
lines: 101   read: GENERATED-DATA
- none

### src/images/Logo160.h
lines: 174   read: GENERATED-DATA
- none

### src/images/Logo240.h
lines: 385   read: GENERATED-DATA
- none

### src/images/MoonIcon.h
lines: 24   read: GENERATED-DATA
- none

### src/main.cpp
lines: 1350   read: full
- [SUSPECT] activityManagerReady (line 195) — read at src/main.cpp:230, no writer anywhere in repo (grep confirmed). Safe mode always falls back to renderSafeModeScreen() instead of activityManager.goToFullScreenMessage().
- [LATCH] safeModeActive (line 194) — states: false → true. Set at L228 in enterSafeMode(). Gates bypassing normal loop processing and entering safe mode hold-to-sleep loop.
- [ONE-WAY] deepSleepInProgress (line 107) — states: false → true. Latched at L575 in enterDeepSleep() before activityManager.goToSleep(); checked at L137 in silentRestart(). Gates suppressing silent restart / heap defragmentation reboots while committing to deep sleep.
- [HANDSHAKE] s_serialOtaSession (line 133, 898, 1225) — states: idle ↔ active OTA flash session. Gated via inProgress() at L134, checked at L138 to suppress silent restarts, checked at L1225 for 30s idle timeout.
- [EDGE] lastStaConnected (line 260) — states: false ↔ true. Set at L267 when STA WiFi connection state transitions. Gates requesting UI update to refresh global status bar icon.
- [TIMER] lastClockRefreshMs (line 273) — timestamp gating periodic clock refresh on main loop every 15 minutes. Set at L281.
- [TIMER] lastActivityTime (line 614) — timestamp reset on button presses, input activations, remote page turns, and USB events. Gates auto-sleep triggering (sleepTimeoutMs, L1231) and idle power saving entry (HalPowerManager::IDLE_POWER_SAVING_MS, L1340).
- [EDGE] bgServerWasRunning (line 1147) — states: false ↔ true. Tracks previous state of background web server running. Detects transition at L1149 to dispatch core::FeatureLifecycle::onBackgroundServerStarted().
- [EDGE] wasReading (line 1164) — states: false ↔ true. Tracks whether reader activity was active last loop iteration. Detects book closure transition (wasReading true -> false) at L1166 to trigger BackgroundWifiCoordinator::requestSession("book closed").
- [FLAGS] screenshotButtonsReleased, screenshotComboActive (line 913, 914, 1199-1216) — states: tracks Power + Down button combo hold and release to trigger screenshot capture exactly once per press combo.
- [LATCH] APP_STATE.pendingScreenshot (line 1203, 1218) — set on screenshot combo trigger, consumed at L1219 to take screenshot via ScreenshotUtil.
- [HANDSHAKE] APP_STATE.pendingFileTransfer (line 1251) — atomic bool set via HTTP POST /api/transfer-mode; consumed via exchange(false) on main loop to transition to file transfer activity.
- [HANDSHAKE] APP_STATE.pendingOpenPath (line 1258) — path set by remote USB/HTTP; taken via takePendingOpenPath() on main loop to open reader activity.
- [HANDSHAKE] APP_STATE.pendingPageTurn (line 1266) — volatile int8_t (-1, 0, 1) set by remote page turn commands; taken via takePendingPageTurn() on main loop to inject virtual activation.
- [LOCAL-LOOP] verifyPowerButtonDuration (line 298-312) — polling loop with timeout and hold measurement detecting whether power button was held long enough to wake vs aborting back to deep sleep.
- [ONE-WAY] displayAndFontsReady (line 586, 608) — states: false → true. Set at L608 in setupDisplayAndFonts(). Gates one-time display, font cache, and renderer initialization.


### src/network/background/BackgroundServerPolicy.cpp
lines: 115   read: full
- see src/network/background/BackgroundServerPolicy.h

### src/network/background/BackgroundServerPolicy.h
lines: 151   read: full
- [EXPLICIT] background_server::ServiceState (line 8-13) — states: Stopped → Running → StopRequested → Wedged. Pure functional transition functions canStart(), requestStop(), noteStopTimeout(), noteCleanupComplete().
- [EXPLICIT] background_server::AutoConnectAction (line 20-33) — states: None, BlockedWaitingForCredential, StartWithLastCredential, NoLastSsid, MissingCredentialForLastSsid, ClearStaleCredentialLatchAndStart. Pure decision output from evaluateAutoConnect().
- [EXPLICIT] background_server::ReconcileAction (line 44-49) — states: None, StopBgWifi, StartUsingCurrentConnection, AttemptAutoConnect. Pure decision output from evaluateReconcile().
- [EXPLICIT] background_server::StartResourceVerdict (line 74-78) — states: Ok, InsufficientFree, InsufficientContiguous. Gated by startMinFreeBytes() and largestContiguousBytes.
- [EXPLICIT] background_server::RunningHeapAction (line 104-107) — states: KeepServing, StopKeepWifi. Gated by evaluateRunningHeap() against OBSERVED_RUNNING_MIN_FREE_BYTES (4860).
- [EXPLICIT] background_server::LingerAction (line 122-125) — states: KeepServing, EndSession. Evaluated by evaluateLinger() against SESSION_LINGER_IDLE_MS (2 min).

### src/network/background/BackgroundWebServer.cpp
lines: 396   read: full
- see src/network/background/BackgroundWebServer.h
- [LATCH] BackgroundWebServer::loop::warnedEmpty (line 241) — function-local static latch gating "No saved WiFi credentials" log to warn once.
- [SUSPECT] BackgroundWebServer::sessionBlocked (declared BackgroundWebServer.h:50) — cleared at L266 in loop(), read at L274 to gate execution, but no writer sets it to true anywhere in the codebase (grep confirmed).

### src/network/background/BackgroundWebServer.h
lines: 74   read: full
- [EXPLICIT] BackgroundWebServer::state (line 28, 44) — states: IDLE → SCANNING → CONNECTING → RUNNING → WAIT_RETRY. Drives the main-loop background web server state machine.
- [HYBRID] BackgroundWebServer::state, wifiOwned, credentialsLoaded, lastAllowRunState (line 44, 56, 55, 53) — explicit state enum augmented by wifiOwned (gates whether stop turns off WiFi), credentialsLoaded (lazy-load latch), and lastAllowRunState (edge detection).
- [TIMER] BackgroundWebServer::stateStartMs (line 45) — timeout timer for SCANNING (SCAN_TIMEOUT_MS: 20s) and CONNECTING (CONNECT_TIMEOUT_MS: 15s).
- [TIMER] BackgroundWebServer::nextRetryMs, retryAttempts (line 46, 47) — backoff timer and attempt counter gating transition from WAIT_RETRY back to SCANNING.
- [TIMER] BackgroundWebServer::allowRunStartMs (line 54) — grace period timer (ALLOW_RUN_GRACE_MS: 500ms) delaying startup after allowRun goes high.
- [EDGE] BackgroundWebServer::lastAllowRunState (line 53) — detects rising edge of effectiveAllowRun to record allowRunStartMs.
- [TOKEN] BackgroundWebServer::scanFailureBurst (line 57) — retry burst counter (0..SCAN_FAILURE_BURST_MAX) gating immediate rescan vs scheduleRetry().
- [NULLABLE] BackgroundWebServer::server (line 63) — std::unique_ptr<CrossPointWebServer>, non-null while server is running.
- [SUSPECT] BackgroundWebServer::sessionBlocked (line 50) — read at BackgroundWebServer.cpp:274, cleared at BackgroundWebServer.cpp:266, no writer sets it to true anywhere in codebase (grep confirmed).

### src/network/background/BackgroundWifiCoordinator.cpp
lines: 276   read: full
- see src/network/background/BackgroundWifiCoordinator.h
- [LOCAL-LOOP] BackgroundWifiCoordinator::waitForStaConnection::deadline (line 183-186) — polling loop with deadline timeout waiting for STA connection.
- [LOCAL-LOOP] BackgroundWifiCoordinator::endTimedSleepWifi::cleanupStarted (line 211-215) — polling loop waiting up to 1000ms for heap reclamation before render.
- [LOCAL-LOOP] BackgroundWifiCoordinator::releaseRadioForReader::started (line 247-251) — polling loop waiting up to 1000ms for inflate window contiguous block reclamation.

### src/network/background/BackgroundWifiCoordinator.h
lines: 54   read: full
- [LATCH] BackgroundWifiCoordinator::sessionRequested_ (line 19) — states: false → true. Set at requestSession(), cleared at endSession(). Gates Smart-mode background WiFi session lifecycle.
- [LATCH] BackgroundWifiCoordinator::sessionStarted_ (line 20) — states: false → true. Set when BG_WIFI starts while sessionRequested_, cleared at endSession(). Distinguishes pending vs active session.
- [LATCH] BackgroundWifiCoordinator::wifiAutoConnectAttempted_ (line 18) — states: false → true. Set when auto-connect launched, cleared at endSession() and releaseRadioForReader(). Gates whether auto-connect is in flight.
- [EDGE] BackgroundWifiCoordinator::lastAutoConnectLoggedAction_ (line 25) — previous action code enum int. Set each attemptAutoConnect() call to suppress redundant logging.

### src/network/background/BackgroundWifiService.cpp
lines: 456   read: full
- see src/network/background/BackgroundWifiService.h
- [TIMER] BackgroundWifiService::run::connectDeadline (line 155) — connect timeout (CONNECT_TIMEOUT_MS: 15s).
- [TIMER] BackgroundWifiService::run::lastActivityMs (line 224) — activity timestamp gating SESSION_LINGER_IDLE_MS (2 min) session idle shutdown.
- [EDGE] BackgroundWifiService::run::lastSeenRequests (line 225) — detects change in requestCount to update lastActivityMs.
- [LOCAL-LOOP] BackgroundWifiService::stop::deadline (line 442) — cooperative shutdown polling loop waiting up to STOP_TIMEOUT_MS (30s) for taskHandle to be cleared.
- [TIMER] shelfLastRefreshEpoch, shelfLastAuthFailureEpoch (line 45, 46) — RTC-persisted epoch timestamps gating library shelf refresh interval and auth-failure backoff across deep sleep.

### src/network/background/BackgroundWifiService.h
lines: 89   read: full
- [HANDSHAKE] BackgroundWifiService::stopRequested, keepWifiOnStop, connected, serving, wifiOwned, requestCount, taskHandle (line 29-35, 28) — cross-task mailbox and volatile state between main thread and FreeRTOS bgwifi task. Set by main thread in stop(), polled and acknowledged by bgwifi task in run().
- [EXPLICIT] BackgroundWifiService::serviceState (line 38) — background_server::ServiceState (Stopped, Running, StopRequested, Wedged).
- [HYBRID] BackgroundWifiService::serviceState, stopRequested, taskHandle (line 38, 29, 28) — explicit ServiceState enum coordinated with stopRequested handshake flag and taskHandle pointer.
- [NULLABLE] BackgroundWifiService::server (line 27) — CrossPointWebServer*, allocated in task run(), freed on task exit.
- [TIMER] BackgroundWifiService::nextStartAllowedMs (line 36) — backoff timer (START_RETRY_MS: 30s) gating deferred restart attempts.
- [LATCH] BackgroundWifiService::shelfRefreshAttempted (line 37) — states: false → true. Set when shelf refresh is attempted during run(), prevents multiple refresh attempts during a session.

### src/network/background/LibraryShelfRefreshPolicy.h
lines: 49   read: full
- [EXPLICIT] library_shelf::RefreshAction (line 11-15) — states: SkipLuxury, PauseHttpThenRetry, Refresh. Pure evaluation function evaluate().
- [TIMER] library_shelf::kAuthBackoffSeconds (line 23) — backoff duration (15 min) evaluated via skipAfterAuthFailure().

### src/network/background/RecoverHeapAfterWifiPolicy.h
lines: 28   read: full
- [EXPLICIT] wifi_heap_recovery::Action (line 7-11) — states: Noop, LeaveWifiForSession, TearDownWifi. Pure evaluation function evaluate().

### src/network/http/BufferedHttpUpload.cpp
lines: 304   read: full
- see src/network/http/BufferedHttpUpload.h
- [EXPLICIT] HTTPUploadStatus (upload.status: UPLOAD_FILE_START, UPLOAD_FILE_WRITE, UPLOAD_FILE_END, UPLOAD_FILE_ABORTED) (line 120, 186, 222, 263) — drives upload state transitions in handleUpload().

### src/network/http/BufferedHttpUpload.h
lines: 65   read: full
- [PARSER] BufferedHttpUploadSession (line 25-63) — incremental streaming upload session driven by WebServer HTTPUploadStatus (START → WRITE* → END / ABORTED).
- [LATCH] BufferedHttpUploadSession::uploadSuccess (line 49) — states: false → true. Set at finalizeUploadReplace() on UPLOAD_FILE_END, cleared in reset() / UPLOAD_FILE_START.
- [LATCH] BufferedHttpUploadSession::targetExisted (line 50) — states: false → true. Records whether target file existed at START, gates atomic replace via backup file.
- [NULLABLE] BufferedHttpUploadSession::uploadBuffer (line 52) — std::unique_ptr<uint8_t[]>, allocated at START, freed at END/ABORT or error.
- [TOKEN] BufferedHttpUploadSession::uploadBufferPos (line 53) — buffer cursor (0..kBufferSize) gating SD flush when buffer full.

### src/network/http/FetchFailure.h
lines: 161   read: full
- [EXPLICIT] http_fetch::Reason (line 8-20) — error states enum: Ok, LowMemory, AllocationFailure, IncompleteBody, InvalidXml, Authentication, TlsHandshake, Connect, HttpStatus, Aborted, Unknown. Classified via pure functions classify() and classifyParse().

### src/network/http/HttpDownloader.cpp
lines: 673   read: full
- see src/network/http/HttpDownloader.h
- [LOCAL-LOOP] performWithRedirects::hop (line 173-182) — redirect following loop up to kMaxRedirects (5 hops).
- [PARSER] DownloadContext / downloadEventHandler (line 462-508) — streaming chunked HTTP download context tracking downloaded vs total bytes, write state, and abort flags.
- [PARSER] FetchContext / fetchEventHandler (line 217-268) — streaming HTTP fetch context tracking receivedBody, expectedBody, bodyComplete, writeOk.

### src/network/http/HttpDownloader.h
lines: 88   read: full
- [EXPLICIT] HttpDownloader::DownloadError (line 29-35) — enum: OK, HTTP_ERROR, FILE_ERROR, ABORTED, TIMEOUT.

### src/network/http/OpdsShelfFetcher.cpp
lines: 46   read: full
- none

### src/network/http/OpdsShelfFetcher.h
lines: 12   read: full
- none

### src/network/ota/FirmwareFlasher.cpp
lines: 369   read: full
- see src/network/ota/FirmwareFlasher.h
- [ONE-WAY] runningPartitionChipId::cached (line 72-84) — function-local static immutable cache of the running image's chip ID read from SPI flash.
- [LOCAL-LOOP] flashFromSdPath (line 330-363) — streaming flash loop advancing streamPos and erasedUpto in interleaved 64KB erase / 4KB write chunks.
- [PARSER] validateImageFile (line 155-275) — streaming multi-segment ESP image parser validating header magic, chip ID, segment headers, XOR checksum, and SHA-256 trailer.

### src/network/ota/FirmwareFlasher.h
lines: 84   read: full
- [EXPLICIT] firmware_flash::Result (line 17-34) — error/status enum: OK, OPEN_FAIL, TOO_SMALL, TOO_LARGE, BAD_MAGIC, BAD_SEGMENTS, BAD_CHECKSUM, BAD_SHA, BAD_CHIP, BAD_SIZE, NO_PARTITION, OOM, READ_FAIL, ERASE_FAIL, WRITE_FAIL, OTADATA_FAIL.

### src/network/ota/OtaBootSwitch.cpp
lines: 86   read: full
- see src/network/ota/OtaBootSwitch.h
- [TOKEN] ota_boot::SelectEntry::ota_seq (line 35, 59) — monotonically increasing sequence counter across the 2 otadata slots, determining the active boot slot and calculating newSeq.
- [EXPLICIT] ota_boot::SelectEntry::ota_state (kOtaImgNew, kOtaImgInvalid, kOtaImgAborted) (line 40, 61) — state of OTA image in slot.

### src/network/ota/OtaBootSwitch.h
lines: 43   read: full
- none

### src/network/ota/OtaUpdater.cpp
lines: 1022   read: full
- see src/network/ota/OtaUpdater.h
- [LOCAL-LOOP] OtaUpdater::installUpdate::attempt (line 796-1011) — multi-attempt retry loop (up to otaMaxAttempts = 3) with exponential backoff for OTA download and flash.
- [TIMER] otaNoProgressTimeoutMs (45s, line 43) — stalled download timeout in installUpdate loop.

### src/network/ota/OtaUpdater.h
lines: 81   read: full
- [EXPLICIT] OtaUpdater::OtaUpdaterError (line 46-56) — error enum: OK, NO_UPDATE, HTTP_ERROR, JSON_PARSE_ERROR, UPDATE_OLDER_ERROR, INTERNAL_UPDATE_ERROR, OOM_ERROR, WRONG_DEVICE_ERROR, UNVERIFIED_ERROR.
- [LATCH] OtaUpdater::updateAvailable (line 28) — states: false → true. Set when newer version detected in checkForUpdate().
- [LATCH] OtaUpdater::render (line 34) — states: false → true. Set during OTA download progress to trigger UI repaint.
- [LATCH] OtaUpdater::factoryResetOnInstall (line 35) — states: false → true. Set if selected bundle requires factory reset.
- [NULLABLE] OtaUpdater::cancelRequested (line 36) — const std::atomic<bool>*, external cancellation flag pointer.

### src/network/ota/OtaWebCheck.cpp
lines: 115   read: full
- see src/network/ota/OtaWebCheck.h
- [HANDSHAKE] otaWebCheckData.state (line 24, 46, 68, 83) — std::atomic<OtaWebCheckState> (Idle → Checking → Done). Set by web server thread in start(), transitioned to Done by background FreeRTOS worker task otaWebCheckTask.

### src/network/ota/OtaWebCheck.h
lines: 40   read: full
- [EXPLICIT] network::OtaWebCheckStatus (line 18-23) — states: Disabled, Idle, Checking, Done.
- [EXPLICIT] network::OtaWebStartResult (line 11-16) — states: Disabled, Started, AlreadyChecking, StartTaskFailed.

### src/network/ota/SerialOtaSession.cpp
lines: 105   read: full
- see src/network/ota/SerialOtaSession.h
- [PARSER] SerialOtaSession::handleCommand (line 28-89) — line-oriented command protocol state machine (OTA_BEGIN → OTA_DATA* → OTA_END / OTA_ABORT).

### src/network/ota/SerialOtaSession.h
lines: 50   read: full
- [LATCH] SerialOtaSession::inProgress_ (line 46) — states: false → true. Set at OTA_BEGIN, cleared at OTA_END / OTA_ABORT or timeout. Gates OTA_DATA and OTA_END commands.
- [TIMER] SerialOtaSession::lastActivityMs_ (line 47) — timestamp updated on every command, checked by checkIdleTimeout() against kIdleTimeoutMs (30s).
- [NULLABLE] SerialOtaSession::decodeBuffer_ (line 48) — std::unique_ptr<uint8_t[]>, allocated on OTA_BEGIN, freed on session end/abort.

### src/network/server/AssetReadApi.cpp
lines: 201   read: full
- [EXPLICIT] CoverFile (Missing, Empty, Present) (line 51) — probe file state gating cover return vs empty marker detection.
- [LATCH] seenFirst (line 117, 142) — JSON array separator latch (first element has no comma, subsequent have commas).

### src/network/server/AssetReadApi.h
lines: 34   read: full
- none

### src/network/server/AssetReadHandlers.cpp
lines: 108   read: full
- [LOCAL-LOOP] CrossPointWebServer::handleCover::sendOk (line 69-95) — streaming socket write loop chunking 1024 bytes with partial write retries.

### src/network/server/CacheInvalidation.cpp
lines: 27   read: full
- none

### src/network/server/CacheInvalidation.h
lines: 12   read: full
- none

### src/network/server/CoreWebRoutes.cpp
lines: 16   read: full
- none

### src/network/server/CoreWebRoutes.h
lines: 23   read: full
- none

### src/network/server/CrossPointWebServer.cpp
lines: 1646   read: full
- see src/network/server/CrossPointWebServer.h
- [NULLABLE] wsInstance (line 88) — file-static pointer to active CrossPointWebServer for C-style WebSocket callbacks.
- [SUSPECT] (anonymous namespace)::wsUploadFile, wsUploadFileName, wsUploadPath, wsUploadSize, wsUploadReceived, wsUploadStartTime, wsUploadInProgress, wsUploadClientNum, wsLastProgressSent, wsLastCompleteName, wsLastCompleteSize, wsLastCompleteAt (line 90-101) — declared file-static in anonymous namespace in CrossPointWebServer.cpp but shadowed by member variables of CrossPointWebServer; never read and never written anywhere in repo (grep confirmed).

### src/network/server/CrossPointWebServer.h
lines: 229   read: full
- [EXPLICIT] CrossPointWebServer::ServerRole (line 58) — Foreground, Background.
- [LATCH] CrossPointWebServer::running (line 100) — states: false → true. Set in begin(), cleared in stop(). Gates handleClient() and isRunning().
- [LATCH] CrossPointWebServer::apMode (line 101) — states: false → true. Set in begin() based on WiFi mode, gates captive portal redirect logic.
- [LATCH] CrossPointWebServer::mdnsStarted (line 102) — states: false → true. Set in ensureMdns(), gates one-time mDNS initialization.
- [LATCH] CrossPointWebServer::udpActive (line 107) — states: false → true. Set in begin(), cleared in stop(). Gates UDP discovery handling in handleClient().
- [LATCH] CrossPointWebServer::wsUploadInProgress (line 119) — states: false → true. Set on valid WS upload start, cleared on completion/abort/stop. Gates WebSocket binary chunk processing and file writes.
- [TOKEN] CrossPointWebServer::wsUploadReceived, wsUploadSize (line 116, 115) — bytes received / total expected in WebSocket upload.
- [PARSER] CrossPointWebServer::FontUploadState (line 187-200) — streaming HTTP font upload state machine tracking magic header buffer (magicHeader, magicHeaderPos), file write buffer, and validation flags (valid, magicChecked).

### src/network/server/DirScan.cpp
lines: 54   read: full
- [LOCAL-LOOP] forEachDirEntry (line 15-46) — loop over root.openNextFile() under SpiBusMutex until done == true.

### src/network/server/DirScan.h
lines: 19   read: full
- none

### src/network/server/FileListApi.cpp
lines: 88   read: full
- none

### src/network/server/FileListApi.h
lines: 22   read: full
- none

### src/network/server/FileMutationApi.cpp
lines: 341   read: full
- [LOCAL-LOOP] deletePaths (line 275-345) — loop deleting list of paths with individual success/failure collection.

### src/network/server/FileMutationApi.h
lines: 29   read: full
- none

### src/network/server/FileMutationHandlers.cpp
lines: 168   read: full
- none

### src/network/server/FileReadApi.cpp
lines: 260   read: full
- [LATCH] seenFirst (line 92, 179) — comma separator latch for JSON serialization.
- [LOCAL-LOOP] streamFileListJson::scanDirectory (line 159-195) — streaming batching loop sending chunks of JSON directory listing to client.

### src/network/server/FileReadApi.h
lines: 44   read: full
- none

### src/network/server/FileReadHandlers.cpp
lines: 96   read: full
- [LOCAL-LOOP] CrossPointWebServer::handleDownload::downloadOk (line 64-88) — streaming file read and WiFiClient write loop chunking 8192 bytes.

### src/network/server/FileRoutes.cpp
lines: 188   read: full
- [LOCAL-LOOP] handleDownload (line 91-96) — file streaming loop reading in 4096-byte chunks and sending content.
- [PARSER] requestArg (line 30-46) — parses URL-encoded form body parameters.

### src/network/server/FileRoutes.h
lines: 19   read: full
- none

### src/network/server/FontListJsonWriter.h
lines: 90   read: full
- [PARSER] FontListJsonWriter (line 14-87) — incremental streaming JSON serializer buffering up to 192 bytes before flushing via server_.sendContent().
- [TOKEN] FontListJsonWriter::length_ (line 86) — buffer cursor (0..BUFFER_SIZE) gating buffer flush.

### src/network/server/NotesApi.cpp
lines: 210   read: full
- [PARSER] readNotesLocked (line 46-95) — line-by-line notes file parser normalizing entries and enforcing kMaxNotes (100).

### src/network/server/NotesApi.h
lines: 19   read: full
- none

### src/network/server/ReadingDataApi.cpp
lines: 71   read: full
- [LATCH] seenFirst (line 14) — comma separator latch for JSON serialization.

### src/network/server/ReadingDataApi.h
lines: 23   read: full
- none

### src/network/server/RecentBookJson.cpp
lines: 51   read: full
- none

### src/network/server/RecentBookJson.h
lines: 14   read: full
- none

### src/network/server/RemoteControlApi.cpp
lines: 157   read: full
- see src/network/server/RemoteControlApi.h

### src/network/server/RemoteControlApi.h
lines: 58   read: full
- [EXPLICIT] network::RemoteControlError (line 11-21) — error enum: None, RemoteOpenBookDisabled, RemotePageTurnDisabled, MissingJsonBody, InvalidJson, MissingPath, InvalidPath, FileNotFound, UnknownButton.

### src/network/server/RemoteKeyboardNetworkSession.cpp
lines: 147   read: full
- see src/network/server/RemoteKeyboardNetworkSession.h

### src/network/server/RemoteKeyboardNetworkSession.h
lines: 38   read: full
- [FLAGS] RemoteKeyboardNetworkSession::State (ready, apMode, usingExistingServer) (line 14-16) — mode flags encoding current network session state.
- [NULLABLE] RemoteKeyboardNetworkSession::ownedServer, dnsServer (line 32, 33) — std::unique_ptr pointers non-null when created for session, reset in end().
- [LATCH] RemoteKeyboardNetworkSession::startedAp (line 35) — states: false → true. Set in startAccessPointAndServer(), cleared in end(). Gates WiFi AP teardown.

### src/network/server/RemoteKeyboardSession.cpp
lines: 105   read: full
- see src/network/server/RemoteKeyboardSession.h

### src/network/server/RemoteKeyboardSession.h
lines: 51   read: full
- [EXPLICIT] RemoteKeyboardSession::SubmitResult (line 11) — Submitted, InvalidSession, TextTooLong.
- [TOKEN] RemoteKeyboardSession::activeId, nextId (line 36, 35) — session generation counter / token gating valid submission, cancellation, and claim matching.
- [LATCH] RemoteKeyboardSession::completed (line 42) — states: false → true. Set when submit() called with valid id, cleared on clearLocked() / takeSubmitted().
- [TIMER] RemoteKeyboardSession::lastClaimAt (line 41) — timestamp of client claim, checked in snapshot() and hasRecentClaim() against freshness window (2500ms).

### src/network/server/SettingsApi.cpp
lines: 231   read: full
- [LATCH] StreamState::first (line 117, 137) — comma prefix latch in streaming settings serializer.

### src/network/server/SettingsApi.h
lines: 29   read: full
- none

### src/network/server/SettingsApply.cpp
lines: 79   read: full
- none

### src/network/server/SettingsApply.h
lines: 28   read: full
- none

### src/network/server/SettingsHandlers.cpp
lines: 58   read: full
- none

### src/network/server/SettingsSnapshotApi.cpp
lines: 64   read: full
- none

### src/network/server/SettingsSnapshotApi.h
lines: 11   read: full
- none

### src/network/server/SleepCoverApi.cpp
lines: 171   read: full
- [LOCAL-LOOP] copyCoverToPinnedPath (line 70-80) — file copy loop in 512-byte chunks.

### src/network/server/SleepCoverApi.h
lines: 28   read: full
- none

### src/network/server/StaticHandlers.cpp
lines: 90   read: full
- [LATCH] APP_STATE.pendingScreenshot (line 86) — latch set on /screenshot request, handled by main loop.

### src/network/server/StatusHandlers.cpp
lines: 64   read: full
- [LATCH] APP_STATE.pendingFileTransfer (line 48) — latch set on /transfer-mode request, handled by main loop to transition to File Transfer screen.

### src/network/server/TodoPlannerApi.cpp
lines: 312   read: full
- [PARSER] todoItemFromJson, appendTodoItemJson (line 72-148) — JSON/TodoItem serializer and deserializer parser.

### src/network/server/TodoPlannerApi.h
lines: 26   read: full
- none

### src/network/server/UploadApi.cpp
lines: 128   read: full
- none

### src/network/server/UploadApi.h
lines: 22   read: full
- none

### src/network/server/WebDAVHandler.cpp
lines: 1048   read: full
- see src/network/server/WebDAVHandler.h
- [EXPLICIT] HTTPMethod (line 30-38, 147-175) — WebDAV method dispatch (OPTIONS, PROPFIND, GET, HEAD, PUT, DELETE, MKCOL, MOVE, COPY, LOCK, UNLOCK).

### src/network/server/WebDAVHandler.h
lines: 58   read: full
- [PARSER] WebDAVHandler (line 18-24) — streaming chunked HTTP PUT upload state machine driven by HTTPRaw status (RAW_START → RAW_WRITE* → RAW_END / RAW_ABORTED).
- [LATCH] WebDAVHandler::_putOk (line 23) — states: false → true. Set at RAW_START, cleared on write error / abort / failed finalize, checked at RAW_END and handlePut().
- [LATCH] WebDAVHandler::_putExisted (line 24) — records whether target existed before PUT for atomic replace.

### src/network/server/WebJsonUtils.cpp
lines: 11   read: full
- none

### src/network/server/WebJsonUtils.h
lines: 11   read: full
- none

### src/network/server/WebRouteTableHandler.cpp
lines: 160   read: full
- none

### src/network/server/WebRouteTableHandler.h
lines: 37   read: full
- none

### src/network/server/WebUtils.h
lines: 20   read: full
- none

### src/network/server/WsUploadHandlers.cpp
lines: 350   read: full
- see src/network/server/CrossPointWebServer.h
- [PARSER] CrossPointWebServer::onWebSocketEvent (line 51-348) — WebSocket upload protocol event loop (WStype_CONNECTED, WStype_TEXT "START:...", WStype_BIN chunks, WStype_DISCONNECTED) transitioning wsUploadInProgress, wsUploadFile, wsUploadReceived, wsUploadOwnerClient.
- [HANDSHAKE] APP_STATE.setPendingPageTurn(1 / -1) (line 128, 133) — mailbox flag to reader activity for remote page turn.

### src/network/wifi/BleCredentialParser.cpp
lines: 99   read: full
- [PARSER] parse (line 89-98) — dispatching credential parser (JSON, WIFI: QR code, delimited CSV/newline).

### src/network/wifi/BleCredentialParser.h
lines: 17   read: full
- none

### src/network/wifi/BleWifiProvisioner.cpp
lines: 217   read: full
- see src/network/wifi/BleWifiProvisioner.h

### src/network/wifi/BleWifiProvisioner.h
lines: 76   read: full
- [HANDSHAKE] BleWifiProvisioner::credentialsReady, pendingSsid, pendingPassword (line 46-48) — BLE callback to main thread mailbox protected by stateMutex. Set in handleIncomingPayload(), cleared in takeCredentials().
- [LATCH] BleWifiProvisioner::running (line 45) — atomic bool tracking active BLE advertising/service state.
- [NULLABLE] BleWifiProvisioner::server, service, characteristic, callbacks, serverCallbacks (line 51-55) — pointers allocated on start(), freed on stop().

### src/network/wifi/WifiEntryPolicy.cpp
lines: 47   read: full
- see src/network/wifi/WifiEntryPolicy.h

### src/network/wifi/WifiEntryPolicy.h
lines: 90   read: full
- [EXPLICIT] wifi_entry::EntryAction (line 8-19) — AdoptExistingLink, ReleaseBackgroundService, AutoConnectLast, ShowCachedNetworks, Scan. Pure policy function evaluateEntry().
- [EXPLICIT] wifi_entry::ScanRetryDecision (line 74-78) — retry flag and delayMs computed by evaluateScanRetry().

### src/network/wifi/WifiScanCache.cpp
lines: 42   read: full
- see src/network/wifi/WifiScanCache.h

### src/network/wifi/WifiScanCache.h
lines: 54   read: full
- [LATCH] WifiScanCache::hasResult (line 53) — states: false → true. Set in store(), cleared in invalidate(). Gates isFresh().
- [TIMER] WifiScanCache::storedAtMs (line 52) — timestamp gating TTL_MS (30s) freshness expiration in isFresh().

### src/network/wifi/WifiUtil.cpp
lines: 11   read: full
- none

### src/network/wifi/WifiUtil.h
lines: 3   read: full
- none

### src/simulator/SimulatorSmokeTest.cpp
lines: 1279   read: full
- [EXPLICIT] SmokeStep (line 43-66) — states: Start, Home, FileBrowser, RecentBooks, Settings, SettingsNavRun, SettingsDone, SettingsPickerRun, SettingsPickerDone, Sleep, Reader, ReaderInput, HomeNav, HomeNavRun, RecoveryRun, SettingsLoopRun, ClaudeServerStart, ClaudeWaitQuestion, ClaudeQuestionReady, ClaudeInputRun, ClaudeWaitDelivery, Done. Simulator smoke test state machine.
- [EXPLICIT] ScriptActionType (line 99-109) — Press, Release, Render, HashFrame, CheckHashDiff, CheckHashSame, CheckAnnotationsPersisted, InjectPhysicalConfirmRelease, SetLongPressActionOff.
- [HYBRID] SimulatorSmokeTest::step, scriptIndex, scriptStep, scriptDoneStep, settleFrames (line 118-126) — explicit SmokeStep machine plus sub-step script execution cursor and frame counter.
- [TOKEN] SimulatorSmokeTest::settleFrames (line 119) — frame countdown counter for settling display/state between actions.
- [EDGE] SimulatorSmokeTest::lastFrameHash (line 127) — previous frame hash for CheckHashDiff / CheckHashSame frame change verification.
- [TIMER] SimulatorSmokeTest::claudeDeadline, claudeDeliverySettleDeadline (line 130, 131) — deadlines for Claude Bridge simulation responses.
- [NULLABLE] SimulatorSmokeTest::claudeServer (line 129) — std::unique_ptr<WebServer>, instantiated during Claude Bridge smoke steps.

### src/simulator/SimulatorSmokeTest.h
lines: 9   read: full
- none

### src/simulator/freertos_compat.h
lines: 75   read: full
- none

### src/simulator/shims/WiFiClient.h
lines: 4   read: full
- none

### src/simulator/shims/esp_app_format.h
lines: 45   read: full
- none

### src/simulator/sim_heap.cpp
lines: 195   read: full
- [ONE-WAY] budget_initialized (line 46) — latch set on first allocation to parse environment variables and initialize heap budgets.
- [TOKEN] live_bytes, max_live_bytes, biggest_alloc (line 26-28) — heap metrics tracking simulated allocation watermark.
- [LATCH] g_sim_reader_options_full_screen, g_sim_reader_preview_dropped (line 21, 24) — smoke test observation latches.

### src/simulator/sim_link_stubs.cpp
lines: 14   read: full
- none

### src/simulator/simulator_stubs.cpp
lines: 38   read: full
- none

### src/util/AnkiStore.cpp
lines: 175   read: full
- none

### src/util/AnkiStore.h
lines: 55   read: full
- none

### src/util/AnnotationStore.cpp
lines: 204   read: full
- see src/util/AnnotationStore.h
- [PARSER] AnnotationStore::loadForBook, saveToFile (line 42-65, 172-192) — binary serialization format (version 1) parsing and writing Annotation records.

### src/util/AnnotationStore.h
lines: 68   read: full
- [LATCH] AnnotationStore::loaded (line 62) — states: false → true. Set in loadForBook(), cleared in unload(). Gates add() and saveToFile().
- [LATCH] AnnotationStore::dirty (line 61) — states: false → true. Set when annotations modified (add, removeAt, updateHints), cleared in saveToFile() / unload().

### src/util/BookCacheUtils.cpp
lines: 37   read: full
- none

### src/util/BookCacheUtils.h
lines: 10   read: full
- none

### src/util/BookProgressDataStore.cpp
lines: 450   read: full
- see src/util/BookProgressDataStore.h
- [PARSER] loadTxtProgressFromCache, loadMarkdownProgressFromCache, loadXtcProgressFromCache, loadEpubProgressFromCache (line 90-390) — binary cache format parsers for progress.bin, index.bin, book.bin, section.bin, and XTC image headers.

### src/util/BookProgressDataStore.h
lines: 29   read: full
- [EXPLICIT] BookProgressDataStore::BookKind (line 8-14) — Unknown, Epub, Txt, Markdown, Xtc.

### src/util/BookSettingsOverride.cpp
lines: 245   read: full
- [NULLABLE] BookSettingsScope::g_active (line 122) — pointer to currently active BookSettingsOverride. Non-null while an overridden book is open, reset in clearActive().
- [FLAGS] BookSettingsOverride::hasFontFamily, hasFontSize, hasLineSpacing, hasScreenMargin, hasParagraphAlignment, hasExtraParagraphSpacing, hasForceParagraphIndents, hasHyphenation, hasTextAntiAliasing, hasImageRendering (line 46-56) — bit/flag mask tracking which settings fields have active per-book overrides.
- [LATCH] BookSettingsOverride::enabled (line 40) — states: false → true. Gates whether per-book settings override global values.

### src/util/BookSettingsOverride.h
lines: 87   read: full
- none

### src/util/ButtonNavigator.cpp
lines: 124   read: full
- see src/util/ButtonNavigator.h

### src/util/ButtonNavigator.h
lines: 58   read: full
- [TIMER] ButtonNavigator::lastContinuousNavTime (line 16) — states: 0 (idle) → timestamp (continuous repeating). Set at ButtonNavigator.cpp:63 on continuous navigation, cleared at ButtonNavigator.cpp:52 on button release. Gates repeat rate in shouldNavigateContinuously() and suppresses onRelease callback if continuous navigation occurred.
- [NULLABLE] ButtonNavigator::mappedInput (line 17) — states: nullptr → initialized pointer. Set at line 25 via setMappedInputManager(). Gates all button input processing.

### src/util/ClaudeBridgeStore.cpp
lines: 96   read: full
- none

### src/util/ClaudeBridgeStore.h
lines: 45   read: full
- none

### src/util/CoverArrivalQueue.h
lines: 67   read: full
- [HANDSHAKE] CoverArrivalQueue::slots_, head_, count_ (lines 64-66) — states: empty (count_ == 0) ↔ queued (count_ > 0, up to 4). Fed by web/WebSocket task via push() at line 19, drained by main loop via pop() at line 33. Ring buffer cross-task queue gating deferred background cover thumbnail generation.

### src/util/CoverThumbHeapPolicy.h
lines: 29   read: full
- none

### src/util/CoverThumbSizes.h
lines: 46   read: full
- none

### src/util/DateUtils.cpp
lines: 251   read: full
- none

### src/util/DateUtils.h
lines: 33   read: full
- none

### src/util/DictionaryLookup.cpp
lines: 100   read: full
- [LOCAL-LOOP] DictionaryLookup::lookup::lo, hi (lines 19-20, 23-97) — binary search range [lo, hi) over file offsets to locate TSV headword.

### src/util/DictionaryLookup.h
lines: 22   read: full
- none

### src/util/FactoryResetUtils.cpp
lines: 106   read: full
- none

### src/util/FactoryResetUtils.h
lines: 6   read: full
- none

### src/util/FirmwareArtifactName.h
lines: 137   read: full
- none

### src/util/FirmwareUpdateHelpers.cpp
lines: 51   read: full
- [PARSER] firmware_update::extractVersionAfterMarker::matchLength, readingVersion (lines 25, 26) — states: matching prefix (readingVersion=false, matchLength 0..N) → reading version string (readingVersion=true). Scans binary stream for marker then extracts version token.

### src/util/FirmwareUpdateHelpers.h
lines: 17   read: full
- none

### src/util/FirmwareUpdateUtil.cpp
lines: 625   read: full
- see src/util/FirmwareUpdateUtil.h
- [EXPLICIT] LocalUpdatePromptAction (line 35) — enum class: Install, SkipForNow, SkipThisVersion, DeleteIt. Dispatched in handleLocalUpdateBootFlow.
- [PARSER] readCrossPointVersionMarker::userAgentMatchLength, bootLogMatchLength, readingVersion (lines 198-200) — states: searching markers (readingVersion=false) → extracting version (readingVersion=true). Scans firmware binary chunks to locate CrossPoint version string.
- [LOCAL-LOOP] promptForLocalUpdate::selectedIndex (lines 404, 409-436) — states: 0 .. 3. UI interaction loop gating user selection for local update prompt actions (Install, SkipForNow, SkipThisVersion, DeleteIt).
- [LOCAL-LOOP] FirmwareUpdateUtil::performLocalUpdate::totalBytesWritten, lastProgress (lines 540, 541, 543-583) — states: 0 .. firmwareSize. Streaming OTA write loop tracking byte progress and gating UI display updates on percentage change.

### src/util/FirmwareUpdateUtil.h
lines: 32   read: full
- none

### src/util/FirmwareVersion.cpp
lines: 145   read: full
- none

### src/util/FirmwareVersion.h
lines: 67   read: full
- none

### src/util/FlashcardsStore.cpp
lines: 493   read: full
- see src/util/FlashcardsStore.h
- [PARSER] CsvState / parseCsvStream::state (lines 45, 61, 113-155) — states: Unquoted → Quoted ↔ QuoteSeen. Character-by-character CSV tokenizer tracking quote escapes and field boundaries.
- [PARSER] parseCsvStream::firstRow, idColumn, frontColumn, backColumn (lines 55-58, 74-94) — states: firstRow=true (schema discovery) → firstRow=false (data records). Detects CSV header column positions on the first row.

### src/util/FlashcardsStore.h
lines: 81   read: full
- [LATCH] FlashcardCardProgress::failed (line 21) — states: false ↔ true. Set at FlashcardsStore.cpp:445 on failed answer (quality < 3), cleared at FlashcardsStore.cpp:452 on success. Gates inclusion in Failed and Due study modes.
- [EXPLICIT] FlashcardStudyMode (lines 37-42) — enum class: All, New, Due, Failed. Controls filtering criteria when constructing the card study queue.
- [EXPLICIT] FlashcardLoadStatus (lines 44-54) — enum class: Ok, Empty, Malformed, TooLarge, TooManyCards, TooManyColumns, RecordTooLarge, FieldTooLarge, IoError. Error and status codes returned by CSV deck parsing.

### src/util/ForkDriftNavigation.cpp
lines: 82   read: full
- none

### src/util/ForkDriftNavigation.h
lines: 44   read: full
- none

### src/util/HarnessCommand.h
lines: 70   read: full
- [EXPLICIT] harness::ButtonCommandStatus (line 13) — enum class: Ok, MissingButton, InvalidHeldDuration. Return status for harness button command parsing.

### src/util/HighlightExporter.cpp
lines: 560   read: full
- see src/util/HighlightExporter.h

### src/util/HighlightExporter.h
lines: 66   read: full
- [EXPLICIT] highlight_export::Format (lines 21-26) — enum: FORMAT_MARKDOWN, FORMAT_MY_CLIPPINGS, FORMAT_KOREADER. Selects export file format and output destination.
- [EXPLICIT] highlight_export::ExportStatus (lines 43-47) — enum class: Ok, Failed, SidecarNotOurs. Return status of exportBook().

### src/util/InputValidation.cpp
lines: 50   read: full
- none

### src/util/InputValidation.h
lines: 15   read: full
- none

### src/util/LibraryShelfStore.cpp
lines: 85   read: full
- none

### src/util/LibraryShelfStore.h
lines: 30   read: full
- none

### src/util/LuaManager.cpp
lines: 922   read: full
- see src/util/LuaManager.h
- [EXPLICIT] NetWifiState (line 24) — enum class: IDLE, CONNECTING, CONNECTED, FAILED. Internal state for the Lua net module WiFi lifecycle.
- [HYBRID] s_wifiState, s_credIdx, s_ownedWifi (lines 24-27) — states: IDLE → CONNECTING → CONNECTED / FAILED. Set at line 517 on l_net_wifi_connect(), updated at lines 527/539 in l_net_wifi_status(), reset at lines 562/697. Gates async WiFi connection polling and credential rotation across frames for Lua plugins.
- [LATCH] s_ownedWifi (line 27) — states: false ↔ true. Set at line 504 when Lua starts WiFi connection, cleared at lines 560/695 on disconnect. Gates whether Lua teardown shuts down device WiFi.

### src/util/LuaManager.h
lines: 50   read: full
- [NULLABLE] LuaManager::L (line 43) — states: nullptr ↔ lua_State*. Allocated in begin() at LuaManager.cpp:650, closed in end() at LuaManager.cpp:686. Gates all Lua VM operations.
- [LATCH] LuaManager::initialized (line 44) — states: false ↔ true. Set at LuaManager.cpp:680 on begin(), cleared at LuaManager.cpp:689 on end(). Gates plugin execution and prevents redundant initialization.
- [LATCH] LuaManager::wantsExit (line 45) — states: false ↔ true. Set via setWantsExit() at line 28 (from sys.exit() Lua binding), cleared by checkAndClearWantsExit() at line 31 and on begin/end. Gates plugin execution loop termination.

### src/util/MaintenanceUtils.cpp
lines: 91   read: full
- none

### src/util/MaintenanceUtils.h
lines: 22   read: full
- none

### src/util/NetworkNames.h
lines: 47   read: full
- none

### src/util/NotesStore.cpp
lines: 74   read: full
- none

### src/util/NotesStore.h
lines: 14   read: full
- none

### src/util/OpdsDownloadFolder.cpp
lines: 122   read: full
- none

### src/util/OpdsDownloadFolder.h
lines: 13   read: full
- none

### src/util/OpdsFilename.cpp
lines: 50   read: full
- see src/util/OpdsFilename.h

### src/util/OpdsFilename.h
lines: 15   read: full
- [EXPLICIT] OpdsFilename::Format (lines 8-11) — enum class: AuthorTitle, TitleAuthor. Selects ordering of author vs title in downloaded OPDS filenames.

### src/util/PathUtils.cpp
lines: 422   read: full
- none

### src/util/PathUtils.h
lines: 96   read: full
- none

### src/util/PokemonBookDataStore.cpp
lines: 82   read: full
- none

### src/util/PokemonBookDataStore.h
lines: 15   read: full
- none

### src/util/PokemonPartySprites.cpp
lines: 87   read: full
- see src/util/PokemonPartySprites.h

### src/util/PokemonPartySprites.h
lines: 31   read: full
- [TOKEN] PokemonPartySprites::RefreshState::retries (line 19) — states: 0 .. 3. Incremented at PokemonPartySprites.cpp:79 when sprites are missing, reset at lines 65/72. Retry limiter gating background sprite cache attempts.
- [EDGE] PokemonPartySprites::RefreshState::cacheFingerprint (line 20) — states: 0 → fingerprint hash. Updated at PokemonPartySprites.cpp:62. Edge detection gating full screen refresh on sprite cache state changes.

### src/util/PokemonProgress.cpp
lines: 124   read: full
- none

### src/util/PokemonProgress.h
lines: 53   read: full
- none

### src/util/PokemonSpriteCache.cpp
lines: 116   read: full
- none

### src/util/PokemonSpriteCache.h
lines: 48   read: full
- none

### src/util/PokemonTeamStore.cpp
lines: 48   read: full
- none

### src/util/PokemonTeamStore.h
lines: 31   read: full
- none

### src/util/QrUtils.cpp
lines: 66   read: full
- none

### src/util/QrUtils.h
lines: 14   read: full
- none

### src/util/RecentBooksStore.cpp
lines: 106   read: full
- none

### src/util/RecentBooksStore.h
lines: 72   read: full
- none

### src/util/ScreenshotInfo.h
lines: 12   read: full
- [EXPLICIT] ScreenshotInfo::ReaderType (line 5) — enum class: None, Epub, Txt, Xtc. Reader kind discriminator stored in screenshot metadata.

### src/util/ScreenshotUtil.cpp
lines: 192   read: full
- none

### src/util/ScreenshotUtil.h
lines: 15   read: full
- none

### src/util/SettingsBackup.cpp
lines: 32   read: full
- none

### src/util/SettingsBackup.h
lines: 10   read: full
- none

### src/util/StringUtils.cpp
lines: 76   read: full
- none

### src/util/StringUtils.h
lines: 14   read: full
- none

### src/util/TerminusApi.cpp
lines: 121   read: full
- see src/util/TerminusApi.h

### src/util/TerminusApi.h
lines: 44   read: full
- [EXPLICIT] terminus_api::RedirectAction (line 22) — enum class: FollowWithCredentials, FollowWithoutCredentials, Refuse. Return action for classifyRedirect.

### src/util/TerminusCredentialStore.cpp
lines: 112   read: full
- none

### src/util/TerminusCredentialStore.h
lines: 60   read: full
- none

### src/util/TerminusRefreshPolicy.h
lines: 101   read: full
- [EXPLICIT] terminus_refresh::StartDecision (lines 35-40) — enum class: Start, AlreadyRunning, DeferBackoff, DeferNoHeap. Return action for classifyStart determining whether background Terminus fetch can proceed.
- [EXPLICIT] terminus_refresh::DashboardTick (lines 60-61) — enum class: Stay, Refresh, Sleep. Decision state machine for charging dashboard main loop tick.

### src/util/TimeSync.cpp
lines: 253   read: full
- see src/util/TimeSync.h
- [LATCH] gPersistedTimeUntrusted (line 25) — states: false ↔ true. Set at line 113 on restoring stale boot timestamp, cleared at lines 144/157/245 on NTP sync or manual time set. Gates shouldSync() and ensureTrustedClock() to force immediate NTP resync before trusting wall clock for TLS certificate checks.
- [HANDSHAKE] syncTaskRunning, syncRequested, pendingResult (lines 41, 42, 44) — states: idle (running=false, result=0) ↔ running (running=true) ↔ result pending (result=±1). Mailbox coordination between main loop and background FreeRTOS NTP sync task.
- [TOKEN] consecutiveFailures (line 45) — states: 0 .. 255. Incremented at line 183 on failed NTP task, reset to 0 at lines 181/246 on success/manual set. Gates backoff delay calculation in nextAttemptDelayMs().
- [EDGE] lastWifiConnected (line 46) — states: false ↔ true. Updated at line 191 to track previous WiFi status. Rising-edge trigger at line 190 forcing immediate NTP sync upon connection.
- [TIMER] loop::lastAttemptMs (line 176) — states: 0 → timestamp. Updated at lines 206/211. Monotonic timer enforcing nextAttemptDelayMs() backoff interval between NTP sync attempts.
- [TIMER] noteBackgroundServerAccess::lastWebAccessSyncMs (line 221) — states: 0 → timestamp. Updated at line 236. Monotonic timer rate-limiting web UI/background ping triggered syncs to kSyncSteadyIntervalMs (15 min).
- [LOCAL-LOOP] TimeSync::syncTimeWithNtpLowMemory::retry (lines 137-152) — states: 0 .. 100. Polling loop with 100ms delays waiting for sntp_get_sync_status() == SNTP_SYNC_STATUS_COMPLETED.

### src/util/TimeSync.h
lines: 43   read: full
- see src/util/TimeSync.cpp

### src/util/TimeSyncPolicy.h
lines: 31   read: full
- none

### src/util/UrlUtils.cpp
lines: 121   read: full
- none

### src/util/UrlUtils.h
lines: 40   read: full
- none

### src/util/WallClockInterval.h
lines: 38   read: full
- none

### src/util/WifiCredentialStore.cpp
lines: 320   read: full
- none

### src/util/WifiCredentialStore.h
lines: 168   read: full
- none

### src/util/WifiScanPolicy.h
lines: 40   read: full
- none

