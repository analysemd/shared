#pragma once

#include <boost/asio.hpp>
#include <google/protobuf/io/zero_copy_stream_impl_lite.h>

namespace streamer {

// Adapts any Boost.Asio SyncReadStream (a plain TCP socket, an SSL stream
// wrapping one, ...) into protobuf's CopyingInputStream interface, what
// CopyingInputStreamAdaptor (and from there,
// ParseDelimitedFromZeroCopyStream) needs to read a length-delimited
// message off the wire, regardless of the underlying transport.
// Templated because two different transports need this: the plain-TCP
// ingest connection (protocol.proto) and the TLS auth connection
// (auth_protocol.proto).
template <typename SyncReadStream>
class GenericInputStream : public google::protobuf::io::CopyingInputStream {
public:
    explicit GenericInputStream(SyncReadStream& stream) : stream_(stream) {}

    int Read(void* buffer, int size) override {
        boost::system::error_code error;
        std::size_t bytesRead = stream_.read_some(boost::asio::buffer(buffer, static_cast<std::size_t>(size)), error);
        if (error) {
            return (error == boost::asio::error::eof) ? 0 : -1;
        }
        return static_cast<int>(bytesRead);
    }

private:
    SyncReadStream& stream_;
};

// The plain-TCP ingest connection's own instantiation of the template
// above.
using SocketInputStream = GenericInputStream<boost::asio::ip::tcp::socket>;

} // namespace streamer
