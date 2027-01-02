//
// Parsetree - Structured Text to Trees and Back
//
// Copyright (C) 2027 Tom Cully <mail@tomcully.com>
// Licensed under the MIT License - see LICENSE
//

// The design, section 13, "Inversion of control": the library takes a buffer, a workspace, limits
// and a sink, all handed to it, and names no file, clock, thread or environment. Section 11, "IoC
// check": fails if a library or plugin header names one. Section 13, "Layout": header-only, no
// .cpp in the library.
//
// The headers under parsetree/ and plugins/ are searched, and the benchmark's, under bench/. The demos
// under tools/ and bench/main.cpp are composition roots, and the tests and fuzz targets are not the
// library: none of them is searched. Comments
// are not searched either: a comment naming getenv is not a call.
//
// Decision 53: nothing under parsetree/, its tests included, names a language. A language is a
// directory under plugins/; they are read from there and listed nowhere.

#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <regex>
#include <sstream>
#include <string>
#include <vector>

#ifndef PARSETREE_SOURCE_DIR
#error "PARSETREE_SOURCE_DIR must name the source tree"
#endif

namespace {

struct Forbidden {
  std::string name;
  std::regex regex;
  // A line the pattern must catch, so that one which has stopped matching anything fails here
  // rather than passing every header.
  std::string example;
};

std::vector<Forbidden> forbidden() {
  return {
      // A clock's now(), not a member of ours that happens to be called now.
      {"clock", std::regex(R"(\b(?:\w+_clock|Clock)::now\(\)|std::time\(|\bgettimeofday\b|\bclock_gettime\b)"), "auto t = std::chrono::steady_clock::now();"},
      {"environment", std::regex(R"(\bgetenv\b|\bgethostname\b|\benviron\b)"), "const char* home = std::getenv(\"HOME\");"},
      {"thread", std::regex(R"(std::j?thread\b|std::async\b|\bpthread_\w+)"), "std::thread worker([] {});"},
      {"process", std::regex(R"(\b(?:fork|vfork|execv\w*|execl\w*|popen|posix_spawn\w*|system)\s*\()"), "if (fork() == 0) {"},
      {"file", std::regex(R"(std::\w*fstream\b|\bfopen\s*\(|std::filesystem\b|<fstream>|<filesystem>|<cstdio>|<iostream>)"), "std::ifstream in(path);"},
      // A POSIX call at global scope: ::open, ::read, ::write and the rest. A sink's open() is not one.
      {"POSIX file call", std::regex(R"((?:^|[^\w.>:])::(?:open|creat|read|write|close|unlink|rename|mkdir|fsync|mmap)\s*\()"),
       "const auto got = ::read(fd, data, size);"},
      {"console", std::regex(R"(std::(?:cout|cerr|clog)\b|\b(?:printf|fprintf|puts|fputs)\s*\()"), "std::cout << node.kind;"},
      {"randomness", std::regex(R"(std::random_device\b|\b(?:rand|srand)\s*\()"), "std::random_device seed;"},
  };
}

const Forbidden& find(const std::vector<Forbidden>& all, const std::string& name) {
  return *std::find_if(all.begin(), all.end(), [&](const Forbidden& each) { return each.name == name; });
}

// The text with // and /* */ comments blanked, line breaks kept, string and character literals kept.
std::string strip_comments(const std::string& text) {
  std::string out;
  out.reserve(text.size());
  std::size_t i = 0;
  while (i < text.size()) {
    const char c = text[i];
    if (c == '"' || c == '\'') {
      std::size_t j = i + 1;
      while (j < text.size() && text[j] != c && text[j] != '\n') j += text[j] == '\\' ? 2 : 1;
      const auto end = std::min(j + 1, text.size());
      out.append(text, i, end - i);
      i = end;
    } else if (text.compare(i, 2, "//") == 0) {
      const auto end = text.find('\n', i);
      i = end == std::string::npos ? text.size() : end;
    } else if (text.compare(i, 2, "/*") == 0) {
      const auto close = text.find("*/", i + 2);
      const auto end = close == std::string::npos ? text.size() : close + 2;
      for (std::size_t k = i; k < end; ++k) {
        if (text[k] == '\n') out.push_back('\n');
      }
      i = end;
    } else {
      out.push_back(c);
      ++i;
    }
  }
  return out;
}

// Every file of the library and the plugins, by repository-relative path: the tests (and their
// data) and the fuzz targets left out, the library's and each plugin's.
std::vector<std::string> library_files(const std::filesystem::path& root, std::initializer_list<const char*> tops = {"parsetree", "plugins"}) {
  std::vector<std::string> out;
  for (const auto* top : tops) {
    if (!std::filesystem::exists(root / top)) continue;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(root / top)) {
      if (!entry.is_regular_file()) continue;
      const auto relative = entry.path().lexically_relative(root).generic_string();
      if (relative.find("/test/") != std::string::npos || relative.find("/fuzz/") != std::string::npos) continue;
      out.push_back(relative);
    }
  }
  std::sort(out.begin(), out.end());
  return out;
}

bool has_suffix(const std::string& name, const std::string& suffix) {
  return name.size() >= suffix.size() && name.compare(name.size() - suffix.size(), suffix.size(), suffix) == 0;
}

bool is_header(const std::string& name) { return has_suffix(name, ".h") || has_suffix(name, ".h.in"); }

}  // namespace

TEST(IocCheck, EveryPatternCatchesWhatItForbids) {
  for (const auto& each : forbidden()) EXPECT_TRUE(std::regex_search(each.example, each.regex)) << each.name;
}

TEST(IocCheck, OursAreNotTheirs) {
  // A member called now(), a sink's own events, and a word that only contains a forbidden one.
  const auto all = forbidden();
  EXPECT_FALSE(std::regex_search(std::string("const auto t = _clock.now();"), find(all, "clock").regex));
  EXPECT_FALSE(std::regex_search(std::string("sink.open(kind, position);"), find(all, "POSIX file call").regex));
  EXPECT_FALSE(std::regex_search(std::string("_sink.close(kind);"), find(all, "POSIX file call").regex));
  EXPECT_FALSE(std::regex_search(std::string("const auto ecosystem = 1;"), find(all, "process").regex));
  EXPECT_FALSE(std::regex_search(std::string("const auto operand = take(frame);"), find(all, "randomness").regex));
}

TEST(IocCheck, CommentsAreNotSearched) {
  EXPECT_EQ(strip_comments("a; // getenv\nb;"), "a; \nb;");
  EXPECT_EQ(strip_comments("a; /* getenv\n fork() */ b;"), "a; \n b;");
  EXPECT_EQ(strip_comments("auto s = \"// not a comment\";"), "auto s = \"// not a comment\";");
  EXPECT_EQ(strip_comments("auto s = \"a \\\" // b\"; // c"), "auto s = \"a \\\" // b\"; ");
  EXPECT_EQ(strip_comments("auto c = '\"'; // d"), "auto c = '\"'; ");
}

TEST(IocCheck, TheLibraryNamesNoFileClockThreadOrEnvironment) {
  const std::filesystem::path root(PARSETREE_SOURCE_DIR);
  const auto files = library_files(root, {"parsetree", "plugins", "bench"});
  const auto all = forbidden();
  std::size_t headers = 0;
  std::string report;
  for (const auto& relative : files) {
    if (!is_header(relative)) continue;
    ++headers;
    std::ifstream in(root / relative, std::ios::binary);
    std::stringstream text;
    text << in.rdbuf();
    std::istringstream lines(strip_comments(text.str()));
    std::string line;
    for (int number = 1; std::getline(lines, line); ++number) {
      for (const auto& each : all) {
        if (std::regex_search(line, each.regex)) report += relative + ":" + std::to_string(number) + ": " + each.name + ": " + line + "\n";
      }
    }
  }
  ASSERT_GT(headers, 0u) << "no library header was found under " << root;
  EXPECT_TRUE(report.empty()) << "a library or plugin header may name none of these:\n" << report;
}

TEST(Layout, TheLibraryIsHeaderOnly) {
  const std::filesystem::path root(PARSETREE_SOURCE_DIR);
  std::string report;
  for (const auto& relative : library_files(root)) {
    if (has_suffix(relative, ".cpp") || has_suffix(relative, ".cc") || has_suffix(relative, ".c")) report += relative + "\n";
  }
  EXPECT_TRUE(report.empty()) << "the library and the plugins are headers only:\n" << report;
}

namespace {

bool word_byte(char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'; }

// Whether text, already in lower case, holds name as a whole word.
bool holds_word(const std::string& text, const std::string& name) {
  for (std::size_t at = text.find(name); at != std::string::npos; at = text.find(name, at + 1)) {
    const bool starts = at == 0 || !word_byte(text[at - 1]);
    const bool ends = at + name.size() == text.size() || !word_byte(text[at + name.size()]);
    if (starts && ends) return true;
  }
  return false;
}

}  // namespace

TEST(Layout, AWordIsFoundWholeAndNotInsideAnother) {
  EXPECT_TRUE(holds_word("as abc does", "abc"));
  EXPECT_TRUE(holds_word("abc", "abc"));
  EXPECT_TRUE(holds_word("the \"abc\" one", "abc"));
  EXPECT_FALSE(holds_word("xabc abcd abc_d 1abc", "abc"));
}

TEST(Layout, TheCoreNamesNoLanguage) {
  const std::filesystem::path root(PARSETREE_SOURCE_DIR);
  std::vector<std::string> languages;
  for (const auto& entry : std::filesystem::directory_iterator(root / "plugins")) {
    if (entry.is_directory()) languages.push_back(entry.path().filename().string());
  }
  ASSERT_FALSE(languages.empty()) << "no plugin directory was found under " << root;
  // Put together here, so that this file does not hold the text it looks for.
  const std::string header = std::string("parsetree/") + "plugins/";
  std::size_t files = 0;
  std::string report;
  for (const auto& entry : std::filesystem::recursive_directory_iterator(root / "parsetree")) {
    if (!entry.is_regular_file()) continue;
    ++files;
    const auto relative = entry.path().lexically_relative(root).generic_string();
    std::ifstream in(entry.path(), std::ios::binary);
    std::string line;
    for (int number = 1; std::getline(in, line); ++number) {
      std::transform(line.begin(), line.end(), line.begin(), [](unsigned char c) { return static_cast<char>(c >= 'A' && c <= 'Z' ? c + 32 : c); });
      if (line.find(header) != std::string::npos) report += relative + ":" + std::to_string(number) + ": a plugin's header\n";
      for (const auto& language : languages) {
        if (holds_word(line, language)) report += relative + ":" + std::to_string(number) + ": " + language + "\n";
      }
    }
  }
  ASSERT_GT(files, 0u) << "no file was found under parsetree/ in " << root;
  EXPECT_TRUE(report.empty()) << "nothing under parsetree/ may name a language or include a plugin:\n" << report;
}
