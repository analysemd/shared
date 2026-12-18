#include "logger.hpp"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include <gtest/gtest.h>

namespace streamer {
namespace {

class LoggerTest : public ::testing::Test {
protected:
    void SetUp() override { path_ = std::filesystem::temp_directory_path() / "streamer_logger_test.log"; }
    void TearDown() override { std::filesystem::remove(path_); }

    std::vector<std::string> readLines() const {
        std::ifstream file(path_);
        std::vector<std::string> lines;
        std::string line;
        while (std::getline(file, line)) {
            lines.push_back(line);
        }
        return lines;
    }

    std::filesystem::path path_;
};

TEST_F(LoggerTest, WritesATimestampedLine) {
    Logger logger(path_);
    logger.log("connection accepted from 1.2.3.4");

    std::vector<std::string> lines = readLines();
    ASSERT_EQ(lines.size(), 1U);
    EXPECT_NE(lines[0].find("connection accepted from 1.2.3.4"), std::string::npos);
    // ISO-8601 UTC: "YYYY-MM-DDTHH:MM:SSZ " prefix, 21 characters before the message.
    EXPECT_EQ(lines[0][4], '-');
    EXPECT_EQ(lines[0][10], 'T');
    EXPECT_EQ(lines[0][19], 'Z');
}

TEST_F(LoggerTest, LogFileIsOwnerOnlyNotWhateverTheUmaskWouldLeaveIt) {
    Logger logger(path_);
    logger.log("test line");

    std::filesystem::perms perms = std::filesystem::status(path_).permissions();
    std::filesystem::perms disallowed = std::filesystem::perms::group_read | std::filesystem::perms::group_write |
                                         std::filesystem::perms::group_exec | std::filesystem::perms::others_read |
                                         std::filesystem::perms::others_write | std::filesystem::perms::others_exec;
    EXPECT_EQ(perms & disallowed, std::filesystem::perms::none)
        << "an audit log readable/writable by anyone other than its owner is an easy tamper/disclosure target";
    EXPECT_NE(perms & std::filesystem::perms::owner_read, std::filesystem::perms::none);
    EXPECT_NE(perms & std::filesystem::perms::owner_write, std::filesystem::perms::none);
}

TEST_F(LoggerTest, ANewLoggerInstanceAppendsRatherThanTruncating) {
    { Logger first(path_); first.log("from the first instance"); }
    { Logger second(path_); second.log("from the second instance"); }

    std::vector<std::string> lines = readLines();
    ASSERT_EQ(lines.size(), 2U);
    EXPECT_NE(lines[0].find("from the first instance"), std::string::npos);
    EXPECT_NE(lines[1].find("from the second instance"), std::string::npos);
}

TEST_F(LoggerTest, ConcurrentCallsFromMultipleThreadsNeverInterleaveOneAnothersLine) {
    Logger logger(path_);
    constexpr int kThreadCount = 8;
    constexpr int kLinesPerThread = 50;

    std::vector<std::thread> threads;
    for (int t = 0; t < kThreadCount; ++t) {
        threads.emplace_back([&logger, t] {
            for (int i = 0; i < kLinesPerThread; ++i) {
                logger.log("thread " + std::to_string(t) + " line " + std::to_string(i));
            }
        });
    }
    for (auto& thread : threads) {
        thread.join();
    }

    std::vector<std::string> lines = readLines();
    // Every line must be a single, uncorrupted "thread N line M". If
    // writes ever interleaved, some line would fail to parse cleanly as
    // exactly that shape.
    ASSERT_EQ(lines.size(), static_cast<std::size_t>(kThreadCount * kLinesPerThread));
    for (const std::string& line : lines) {
        EXPECT_NE(line.find("thread "), std::string::npos);
        EXPECT_NE(line.find(" line "), std::string::npos);
    }
}

TEST_F(LoggerTest, StaysAtOrBelowTheCapByDroppingTheOldestLine) {
    Logger logger(path_);
    for (std::size_t i = 0; i < Logger::kMaxLines + 10; ++i) {
        logger.log("line " + std::to_string(i));
    }

    std::vector<std::string> lines = readLines();
    EXPECT_EQ(lines.size(), Logger::kMaxLines);
    // The oldest 10 lines (0..9) must be gone; line 10 is now the oldest
    // survivor, and the newest line logged is still the last one.
    EXPECT_NE(lines.front().find("line 10"), std::string::npos);
    EXPECT_NE(lines.back().find("line " + std::to_string(Logger::kMaxLines + 9)), std::string::npos);
}

TEST_F(LoggerTest, ReopeningAFileAlreadyOverTheCapTrimsItImmediately) {
    {
        std::ofstream oversized(path_);
        for (std::size_t i = 0; i < Logger::kMaxLines + 5; ++i) {
            oversized << "2026-01-01T00:00:00Z preexisting line " << i << "\n";
        }
    }

    Logger logger(path_);
    EXPECT_EQ(readLines().size(), Logger::kMaxLines) << "trimmed at construction, before any log() call";

    logger.log("fresh line");
    std::vector<std::string> lines = readLines();
    EXPECT_EQ(lines.size(), Logger::kMaxLines);
    EXPECT_NE(lines.back().find("fresh line"), std::string::npos);
}

} // namespace
} // namespace streamer
