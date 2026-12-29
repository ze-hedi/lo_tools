// The header-only helpers of xpansion_interfaces
#include <gtest/gtest.h>

#include <regex>

#include "antares-xpansion/xpansion_interfaces/Clock.h"
#include "antares-xpansion/xpansion_interfaces/ILogger.h"
#include "antares-xpansion/xpansion_interfaces/LogUtils.h"
#include "antares-xpansion/xpansion_interfaces/LoggerUtils.h"
#include "antares-xpansion/xpansion_interfaces/StringManip.h"

using StringManip::split;
using StringManip::StringUtils;
using StringManip::trim;
using StringManip::trim_in_place;
using Strings = std::vector<std::string>;

TEST(StringManip, Trim)
{
    EXPECT_EQ(trim("  a b \t\n"), "a b");
    EXPECT_EQ(trim("ab"), "ab");
    EXPECT_EQ(trim(""), "");
    EXPECT_EQ(trim(" \t "), "");
}

TEST(StringManip, TrimInPlace)
{
    std::string s = "\t x y  ";
    EXPECT_EQ(&trim_in_place(s), &s);
    EXPECT_EQ(s, "x y");
    std::string blank = "   ";
    EXPECT_EQ(trim_in_place(blank), "");
}

TEST(StringManip, SplitOnACharacter)
{
    EXPECT_EQ(split("a b c"), (Strings{"a", "b", "c"}));
    EXPECT_EQ(split("a,,b", ','), (Strings{"a", "", "b"}));
    EXPECT_EQ(split("a,b,", ','), (Strings{"a", "b"}));
    EXPECT_EQ(split(",a", ','), (Strings{"", "a"}));
    EXPECT_EQ(split("abc", ','), (Strings{"abc"}));
    EXPECT_EQ(split("", ','), Strings{});
}

TEST(StringManip, SplitOnAString)
{
    EXPECT_EQ(split("a::b::c", std::string_view("::")), (Strings{"a", "b", "c"}));
    // The input is trimmed first
    EXPECT_EQ(split("  a -> b  ", std::string_view(" -> ")), (Strings{"a", "b"}));
    EXPECT_EQ(split("a::", std::string_view("::")), (Strings{"a"}));
    EXPECT_EQ(split("abc", std::string_view("::")), (Strings{"abc"}));
    EXPECT_EQ(split("   ", std::string_view("::")), Strings{});
}

TEST(StringManip, ToLowercaseAndContains)
{
    EXPECT_EQ(StringUtils::ToLowercase("PDLP_Gpu 1"), "pdlp_gpu 1");
    EXPECT_EQ(StringUtils::ToLowercase(""), "");
    EXPECT_TRUE(StringUtils::contains("multisolver", "solve"));
    EXPECT_TRUE(StringUtils::contains("abc", ""));
    EXPECT_FALSE(StringUtils::contains("abc", "abcd"));
}

TEST(LogUtils, LogLocation)
{
    EXPECT_EQ(LogUtils::LogLocationToStr(12, "file.cpp", "func"),
              "Logged from function 'func' in file 'file.cpp' at line 12.\n");
    EXPECT_NE(LOGLOCATION.find("test_xpansion_interfaces.cpp"), std::string::npos);
}

TEST(LogUtils, XpansionErrorKeepsTheMessage)
{
    const LogUtils::XpansionError<std::runtime_error> error("boom", "where: ");
    EXPECT_STREQ(error.what(), "where: boom");
    EXPECT_EQ(error.ErrorMessage(), "boom");

    const LogUtils::XpansionError<std::invalid_argument> prefixed("pre ", "boom", "where: ");
    EXPECT_STREQ(prefixed.what(), "where: pre boom");
    EXPECT_EQ(prefixed.ErrorMessage(), "boom");
}

TEST(LogUtils, LogLevelNames)
{
    using LogUtils::LOGLEVEL;
    EXPECT_EQ(LogUtils::LogLevelToStr(LOGLEVEL::TRACE), "TRACE");
    EXPECT_EQ(LogUtils::LogLevelToStr(LOGLEVEL::DEBUG), "DEBUG");
    EXPECT_EQ(LogUtils::LogLevelToStr(LOGLEVEL::INFO), "INFO");
    EXPECT_EQ(LogUtils::LogLevelToStr(LOGLEVEL::WARNING), "WARNING");
    EXPECT_EQ(LogUtils::LogLevelToStr(LOGLEVEL::ERR), "ERROR");
    EXPECT_EQ(LogUtils::LogLevelToStr(LOGLEVEL::FATAL), "FATAL");
    EXPECT_EQ(LogUtils::LogLevelToStr(LOGLEVEL::NONE), "");
}

TEST(Clock, TimeToStrFormat)
{
    Clock clock;
    const std::time_t now = clock.getTime();
    EXPECT_GT(now, 0);
    EXPECT_LE(std::abs(now - std::time(nullptr)), 1);
    const std::string str = clock_utils::timeToStr(now);
    EXPECT_TRUE(std::regex_match(str, std::regex(R"(\d{2}-\d{2}-\d{4} \d{2}:\d{2}:\d{2})")))
      << str;

    struct tm local_time;
    localtime_platform(now, local_time);
    EXPECT_EQ(str.substr(6, 4), std::to_string(1900 + local_time.tm_year));
}

TEST(LoggerUtils, PrefixMessage)
{
    const std::string prefix = PrefixMessage(LogUtils::LOGLEVEL::WARNING, "Benders");
    EXPECT_TRUE(std::regex_match(
      prefix,
      std::regex(R"(\[Benders\]\[WARNING \d{2}-\d{2}-\d{4} \d{2}:\d{2}:\d{2}\] )")))
      << prefix;
}

TEST(ILogger, StoppingCriterionNames)
{
    EXPECT_EQ(criterion_to_str(StoppingCriterion::absolute_gap), "absolute gap");
    EXPECT_EQ(criterion_to_str(StoppingCriterion::relative_gap), "relative gap");
    EXPECT_EQ(criterion_to_str(StoppingCriterion::max_iteration), "maximum iterations");
    EXPECT_EQ(criterion_to_str(StoppingCriterion::timelimit), "timelimit");
    EXPECT_EQ(criterion_to_str(StoppingCriterion::empty), "");
}

namespace
{
struct RecordingLogger: ILoggerXpansion
{
    std::vector<std::string> events;

    void display_message(const std::string& str) override
    {
        events.push_back("msg:" + str);
    }

    void display_message(const std::string& str,
                         LogUtils::LOGLEVEL level,
                         const std::string& context) override
    {
        events.push_back(context + ":" + LogUtils::LogLevelToStr(level) + ":" + str);
    }

    void PrintIterationSeparatorBegin() override
    {
        events.emplace_back("begin");
    }

    void PrintIterationSeparatorEnd() override
    {
        events.emplace_back("end");
    }
};
} // namespace

TEST(ILogger, BendersLoggerBaseForwardsToEveryLogger)
{
    auto first = std::make_shared<RecordingLogger>();
    auto second = std::make_shared<RecordingLogger>();
    BendersLoggerBase logger;
    logger.AddLogger(first);
    logger.AddLogger(second);

    logger.display_message("hello");
    std::ostringstream stream;
    stream << "value " << 3;
    // BendersLoggerBase hides the ostringstream overload of ILoggerXpansion
    static_cast<ILoggerXpansion&>(logger).display_message(stream);
    logger.display_message("careful", LogUtils::LOGLEVEL::WARNING, "Benders");
    logger.PrintIterationSeparatorBegin();
    logger.PrintIterationSeparatorEnd();

    const Strings expected{"msg:hello", "msg:value 3", "Benders:WARNING:careful", "begin", "end"};
    EXPECT_EQ(first->events, expected);
    EXPECT_EQ(second->events, expected);
}

TEST(ILogger, EmptyLoggerDoesNothing)
{
    EmptyLogger logger;
    EXPECT_NO_THROW(logger.display_message("x"));
    EXPECT_NO_THROW(logger.display_message("x", LogUtils::LOGLEVEL::INFO, "ctx"));
    EXPECT_NO_THROW(logger.PrintIterationSeparatorBegin());
    EXPECT_NO_THROW(logger.PrintIterationSeparatorEnd());
}
