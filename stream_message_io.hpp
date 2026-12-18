#pragma once

#include <sstream>
#include <string>

#include <boost/asio.hpp>
#include <boost/asio/spawn.hpp>
#include <google/protobuf/io/zero_copy_stream_impl_lite.h>
#include <google/protobuf/util/delimited_message_util.h>

#include "protocol.pb.h"

namespace streamer {

// Serializes `message` with a length-delimited prefix and writes it to
// `stream`, blocking until the write completes. Generic over both the
// transport (SyncWriteStream: a plain socket, an SSL stream, ...) and the
// message type, since protocol.proto's StreamMessage (the ingest
// connection) and auth_protocol.proto's LoginRequest/LoginResponse (the
// TLS auth connection) both need exactly this framing.
template <typename SyncWriteStream, typename Message>
void sendDelimitedMessage(SyncWriteStream& stream, const Message& message) {
    std::ostringstream serialized;
    google::protobuf::util::SerializeDelimitedToOstream(message, &serialized);
    std::string bytes = serialized.str();
    boost::asio::write(stream, boost::asio::buffer(bytes));
}

// Reads one length-delimited message from `adaptor` into `message`.
// Returns false on a clean end-of-stream or a malformed message; the
// caller can't tell those apart from this alone, matching what
// ParseDelimitedFromZeroCopyStream itself exposes.
//
// Works completely unchanged for an async caller too: `adaptor` only
// ever sees protobuf's own CopyingInputStream interface, so whether the
// underlying reads are actually synchronous (GenericInputStream, see
// socket_input_stream.hpp) or suspend a coroutine instead
// (AsyncGenericInputStream, see async_socket_input_stream.hpp) is
// invisible from here -- that's the whole reason this function has no
// separate async twin, unlike sendDelimitedMessageAsync below.
template <typename Message>
bool receiveDelimitedMessage(google::protobuf::io::CopyingInputStreamAdaptor& adaptor, Message& message) {
    bool cleanEof = false;
    return google::protobuf::util::ParseDelimitedFromZeroCopyStream(&message, &adaptor, &cleanEof);
}

// The plain-TCP ingest connection's own instantiation of the template
// above.
inline void sendStreamMessage(boost::asio::ip::tcp::socket& socket, const StreamMessage& message) {
    sendDelimitedMessage(socket, message);
}

// Async counterpart to sendDelimitedMessage above: unlike the read
// side, there's no way to bridge the write path with a single adaptor
// class, since boost::asio::write's own blocking wait genuinely has to
// become an async_write suspending on `yield` instead -- serializing
// `message` itself is already synchronous, CPU-only work either way,
// so only the actual socket write changes shape.
template <typename AsyncWriteStream, typename Message>
void sendDelimitedMessageAsync(AsyncWriteStream& stream, const Message& message, boost::asio::yield_context yield) {
    std::ostringstream serialized;
    google::protobuf::util::SerializeDelimitedToOstream(message, &serialized);
    std::string bytes = serialized.str();
    boost::asio::async_write(stream, boost::asio::buffer(bytes), yield);
}

} // namespace streamer
