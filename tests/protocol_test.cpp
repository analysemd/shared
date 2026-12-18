#include "protocol.pb.h"

#include <gtest/gtest.h>

namespace streamer {
namespace {

TEST(HandshakeTest, TruncatedInputFailsToParse) {
    Handshake original;
    original.set_protocol_version(1);
    original.set_sha256(std::string(32, '\x42'));
    original.set_atom_count(1500);
    original.set_aux_file_count(3);

    std::string bytes = original.SerializeAsString();
    ASSERT_GT(bytes.size(), 4U);
    std::string truncated = bytes.substr(0, bytes.size() - 4);

    Handshake parsed;
    EXPECT_FALSE(parsed.ParseFromString(truncated));
}

TEST(StreamMessageTest, OneofCarriesFrame) {
    StreamMessage message;
    Frame* frame = message.mutable_frame();
    frame->set_step(5);
    frame->set_time(2.5F);

    std::string bytes = message.SerializeAsString();

    StreamMessage parsed;
    ASSERT_TRUE(parsed.ParseFromString(bytes));

    ASSERT_EQ(parsed.payload_case(), StreamMessage::kFrame);
    EXPECT_EQ(parsed.frame().step(), 5);
    EXPECT_FLOAT_EQ(parsed.frame().time(), 2.5F);
}

}  // namespace
}  // namespace streamer
