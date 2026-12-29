#include <gtest/gtest.h>

#include "antares-xpansion/multisolver_interface/SolverConfig.h"
#include "antares-xpansion/xpansion_interfaces/LogUtils.h"

TEST(SolverConfig, NameIsLowercase)
{
    EXPECT_EQ(SolverConfig("HiGHS").Name(), "highs");
    EXPECT_EQ(SolverConfig("PDLP_GPU").Name(), "pdlp_gpu");
    EXPECT_EQ(SolverConfig("POPSO").Name(), "popso");
}

TEST(SolverConfig, EveryKnownNameIsAccepted)
{
    for (const std::string name:
         {"clp", "cbc", "coin", "xpress", "highs", "pdlp", "pdlp_gpu", "popso"})
    {
        EXPECT_NO_THROW(SolverConfig{name}) << name;
    }
}

TEST(SolverConfig, UnknownNameThrows)
{
    EXPECT_THROW(SolverConfig("gurobi"), LogUtils::XpansionError<std::invalid_argument>);
    EXPECT_THROW(SolverConfig(""), LogUtils::XpansionError<std::invalid_argument>);
}

TEST(SolverConfig, ComparisonIgnoresCase)
{
    const SolverConfig config("Xpress");
    EXPECT_TRUE(config == "XPRESS");
    EXPECT_TRUE(config == "xpress");
    EXPECT_FALSE(config == "highs");
    EXPECT_FALSE(config == "xpres");
    EXPECT_FALSE(config == "xpresss");
}

TEST(SolverConfig, AssignAName)
{
    SolverConfig config("highs");
    config = std::string("POPSO");
    EXPECT_EQ(config.Name(), "popso");
    EXPECT_THROW(config = std::string("nope"), LogUtils::XpansionError<std::invalid_argument>);
}

TEST(SolverConfig, FileNameUsesSaveFormatOfTheSolver)
{
    // Only XPRESS saves and restores its own format
    EXPECT_EQ(SolverConfig("xpress").FileName("dir/master"), "dir/master.svf");
    EXPECT_EQ(SolverConfig("xpress").FileName("dir/master.mps"), "dir/master.svf");
    for (const std::string name: {"highs", "pdlp", "pdlp_gpu", "popso", "clp", "cbc", "coin"})
    {
        EXPECT_EQ(SolverConfig(name).FileName("dir/master"), "dir/master.mps") << name;
        EXPECT_EQ(SolverConfig(name).FileName("sub.svf"), "sub.mps") << name;
    }
}

TEST(SolverConfig, CopyAndMove)
{
    SolverConfig config("popso");
    SolverConfig copy(config);
    EXPECT_EQ(copy.Name(), "popso");
    SolverConfig moved(std::move(copy));
    EXPECT_EQ(moved.Name(), "popso");
    SolverConfig other("highs");
    other = config;
    EXPECT_EQ(other.Name(), "popso");
}
