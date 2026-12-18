#pragma once

#include <boost/asio.hpp>
#include <google/protobuf/io/zero_copy_stream_impl_lite.h>

namespace streamer {

// Async counterpart to socket_input_stream.hpp's GenericInputStream:
// implements protobuf's CopyingInputStream interface via
// async_read_some + a yield_context instead of a raw blocking
// read_some(), so ParseDelimitedFromZeroCopyStream -- and every
// existing receiveDelimitedMessage call site -- works completely
// unmodified inside a coroutine. This one class is the entire bridge:
// a CopyingInputStreamAdaptor constructed from this instead of
// GenericInputStream is indistinguishable to any code reading through
// it, but each underlying read now suspends the calling coroutine
// (freeing the reactor thread to service other connections in the
// meantime) instead of blocking an OS thread for however long the peer
// takes to send more bytes.
//
// yield_[error] (not plain yield_) is used deliberately: Read()'s own
// contract is a plain int return with no exception path, so any
// failure has to become CopyingInputStream's own "0 means clean EOF,
// negative means a real error" convention -- there's nowhere for a
// thrown boost::system::system_error to go from inside a virtual
// override protobuf's own C++ internals call directly.
template <typename AsyncReadStream>
class AsyncGenericInputStream : public google::protobuf::io::CopyingInputStream {
public:
    AsyncGenericInputStream(AsyncReadStream& stream, boost::asio::yield_context yield)
        : stream_(stream), yield_(yield), usingCoroutine_(true) {}

    // Switches this object from coroutine-driven async reads to plain
    // blocking ones, in place. Exists for exactly one situation: a
    // connection that negotiates as a coroutine (async reads) and then
    // hands off to a dedicated OS thread for its remaining, deliberately
    // synchronous lifetime (see Receiver/src/ingest/ingest.cpp's own
    // negotiateSession and main.cpp's handleIngestConnection/
    // runIngestSession split) -- there is no coroutine left to suspend
    // once that thread takes over, so `yield` would be not just useless
    // but unsafe to invoke from that point on.
    //
    // This has to be the *same* object across that handoff, not a fresh
    // one built for the second half: protobuf's own
    // CopyingInputStreamAdaptor (whatever wraps this) retains internally
    // whatever it over-read past one message's own delimiter (see its
    // BackUp()), and that buffered state would be silently dropped if a
    // new adaptor/stream pair were constructed instead -- exactly the
    // bytes a pipelined Sender's next message would start with.
    void detachFromCoroutine() { usingCoroutine_ = false; }

    int Read(void* buffer, int size) override {
        boost::system::error_code error;
        std::size_t bytesRead;
        if (usingCoroutine_) {
            bytesRead =
                stream_.async_read_some(boost::asio::buffer(buffer, static_cast<std::size_t>(size)), yield_[error]);
        } else {
            bytesRead = stream_.read_some(boost::asio::buffer(buffer, static_cast<std::size_t>(size)), error);
        }
        if (error) {
            return (error == boost::asio::error::eof) ? 0 : -1;
        }
        return static_cast<int>(bytesRead);
    }

private:
    AsyncReadStream& stream_;
    boost::asio::yield_context yield_;
    bool usingCoroutine_;
};

} // namespace streamer
