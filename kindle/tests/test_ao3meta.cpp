// Tests the AO3 reader (src/ao3_meta.h) on sample AO3 and FanFicFare prefaces.
#include "ao3_meta.h"

#include <cstdio>
#include <string>

static int failures = 0;
template <typename A, typename B>
static void eq(const A& got, const B& want, const char* what) {
  if (!(got == want)) {
    ++failures;
    std::printf("FAIL %s\n", what);
  }
}
static void eqs(const std::string& got, const std::string& want, const char* what) {
  if (got != want) {
    ++failures;
    std::printf("FAIL %s: got [%s], want [%s]\n", what, got.c_str(), want.c_str());
  }
}

int main() {
  using namespace cindro3;
  // A made-up preface page in the shape of AO3's own epub download.
  const std::string nativeOpf = R"(
<package><metadata>
<dc:title>A Title &amp; More</dc:title>
<dc:creator opf:role="aut">someone</dc:creator>
<dc:identifier>https://archiveofourown.org/works/123456</dc:identifier>
</metadata>
<manifest>
<item id="cover" href="cover.xhtml" media-type="application/xhtml+xml"/>
<item id="preface" href="Text/preface%20page.xhtml" media-type="application/xhtml+xml"/>
</manifest>
<spine><itemref idref="cover"/><itemref idref="preface"/></spine></package>)";
  const std::string nativePreface = R"(
<html><head><title>A Title</title><style>p { color: red; }</style></head><body>
<div class="meta"><dl class="tags">
<dt>Rating:</dt>
<dd><a href="https://archiveofourown.org/tags/Teen">Teen And Up Audiences</a></dd>
<dt>Archive Warning:</dt>
<dd><a href="x">No Archive Warnings Apply</a></dd>
<dt>Category:</dt>
<dd><a href="x">F/F</a></dd>
<dt>Fandom:</dt>
<dd><a href="x">Star Trek: Discovery</a>, <a href="x">Star Trek</a></dd>
<dt>Relationship:</dt>
<dd><a href="x">Michael Burnham/Sylvia Tilly</a>, <a href="x">Original Female Character/Other(s)</a></dd>
<dt>Character:</dt>
<dd><a href="x">Michael Burnham</a>, <a href="x">Sylvia Tilly</a></dd>
<dt>Additional Tags:</dt>
<dd><a href="x">Fluff</a>, <a href="x">Hurt/Comfort</a></dd>
<dt>Language:</dt>
<dd>English</dd>
<dt>Series:</dt>
<dd>Part 2 of <a href="x">The Stars Series</a></dd>
<dt>Stats:</dt>
<dd>Published: 2023-01-05 Updated: 2023-03-10 Words: 12,345 Chapters: 3/?</dd>
</dl>
<h1>A Title &amp; More</h1>
<div class="byline">by <a rel="author" href="x">someone</a></div>
<p>Summary</p>
<blockquote class="userstuff"><p>First para.</p><p>Second &#8217; para.</p></blockquote>
<p>Posted originally on the <a href="http://archiveofourown.org/">Archive of Our Own</a> at
<a href="http://archiveofourown.org/works/123456">http://archiveofourown.org/works/123456</a>.</p>
</div></body></html>)";

  Ao3Fic b;
  if (!ao3meta::parse(nativeOpf, {"<html><body><img src='cover.jpg'/></body></html>", nativePreface}, &b)) {
    std::printf("FAIL native fic not recognised\n");
    return 1;
  }
  eqs(b.title, "A Title & More", "native title");
  eqs(b.author, "someone", "native author");
  eqs(b.workId, "123456", "native work id");
  eq(b.rating, 'T', "native rating");
  eq(b.warning, '-', "native warning");
  eqs(b.fandom(), "Star Trek: Discovery", "native fandom");
  eq(b.fandoms.size(), 2u, "native fandom count");
  eqs(b.categories.empty() ? "" : b.categories[0], "F/F", "native category");
  eqs(b.relationships.size() > 0 ? b.relationships[0] : "", "Michael Burnham/Sylvia Tilly", "native rel 1");
  eqs(b.relationships.size() > 1 ? b.relationships[1] : "", "Original Female Character/Other", "native rel 2 (brackets removed)");
  eqs(b.tags.size() > 1 ? b.tags[1] : "", "Hurt/Comfort", "native tag");
  eqs(b.series, "The Stars Series", "native series");
  eq(b.seriesPart, 2, "native series part");
  eq(b.words, 12345L, "native words");
  eq(b.chapters, 3, "native chapters");
  eq(b.chaptersTotal, 0, "native total (unknown)");
  eq(b.complete, false, "native complete");
  eqs(b.published, "2023-01-05", "native published");
  eqs(b.updated, "2023-03-10", "native updated");
  eqs(b.summary, "First para.\nSecond ’ para.", "native summary");

  // A made-up title page in the shape of a FanFicFare epub.
  const std::string fffOpf = R"(
<package><metadata><dc:title>Other Title</dc:title><dc:creator>Author Two</dc:creator>
<dc:creator>Author Three</dc:creator>
<dc:source>https://archiveofourown.org/works/654321</dc:source></metadata>
<manifest><item href="OEBPS/title_page.xhtml" id="title_page"/></manifest>
<spine><itemref idref="title_page" linear="yes"/></spine></package>)";
  const std::string fffTitle = R"(
<html><body><h3><a href="https://archiveofourown.org/works/654321">Other Title</a> by <a>Author Two</a></h3>
<div>
<b>Category:</b> Good Omens (TV)<br />
<b>Genre:</b> Angst, Fluff<br />
<b>Characters:</b> Aziraphale, Crowley<br />
<b>Relationships:</b> Aziraphale/Crowley (Good Omens)<br />
<b>Series:</b> Ineffable [3]<br />
<b>Status:</b> Completed<br />
<b>Published:</b> 2020-01-01<br />
<b>Updated:</b> 2020-02-02<br />
<b>Rating:</b> Explicit<br />
<b>Warnings:</b> Creator Chose Not To Use Archive Warnings<br />
<b>Chapters:</b> 4<br />
<b>Words:</b> 45,678<br />
<b>Summary:</b> <p>Line one.</p><p>Line two.</p>
</div></body></html>)";
  Ao3Fic f;
  if (!ao3meta::parse(fffOpf, {fffTitle}, &f)) {
    std::printf("FAIL FanFicFare fic not recognised\n");
    return 1;
  }
  eqs(f.author, "Author Two, Author Three", "fff authors");
  eqs(f.workId, "654321", "fff work id");
  eqs(f.fandom(), "Good Omens (TV)", "fff fandom from Category");
  eqs(f.relationships.empty() ? "" : f.relationships[0], "Aziraphale/Crowley", "fff relationship");
  eqs(f.tags.empty() ? "" : f.tags[0], "Angst", "fff tags from Genre");
  eqs(f.series, "Ineffable", "fff series");
  eq(f.seriesPart, 3, "fff series part");
  eq(f.rating, 'E', "fff rating");
  eq(f.warning, 'B', "fff warning");
  eq(f.chapters, 4, "fff chapters");
  eq(f.complete, true, "fff complete");
  eq(f.words, 45678L, "fff words");
  eqs(f.updated, "2020-02-02", "fff updated");
  {  // "Incomplete" contains "complete": it must not count as finished.
    std::string wip = fffTitle;
    wip.replace(wip.find("Status:</b> Completed"), std::string("Status:</b> Completed").size(), "Status:</b> Incomplete");
    Ao3Fic g;
    if (ao3meta::parse(fffOpf, {wip}, &g)) eq(g.complete, false, "fff Incomplete is not complete");
    else std::printf("FAIL FanFicFare WIP not recognised\n");
  }
  eqs(f.summary, "Line one.\nLine two.", "fff summary");

  // Spine paths are resolved against the OPF folder and %20 is decoded.
  const auto paths = ao3meta::spinePaths(nativeOpf, "OEBPS/content.opf", 3);
  eqs(paths.size() > 1 ? paths[1] : "", "OEBPS/Text/preface page.xhtml", "spine path");

  // A normal (non-AO3) book is ignored.
  Ao3Fic plain;
  eq(ao3meta::parse("<package><dc:title>Plain</dc:title></package>", {"<p>Chapter one</p>"}, &plain), false, "plain book");

  if (failures == 0) std::printf("ao3meta: all tests passed\n");
  return failures == 0 ? 0 : 1;
}
