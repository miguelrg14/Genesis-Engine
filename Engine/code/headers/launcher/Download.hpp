// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#pragma once

#include <cstdint>
#include <functional>
#include <span>
#include <stop_token>
#include <string>
#include <string_view>

namespace engine::launcher
{

    /// The releases of the repository by its number: it survives a change of its name or of the account.
    constexpr const char * releases_address = "https://api.github.com/repositories/1470080817/releases?per_page=30";

    /// SHA-256 of what is added, with the one of Windows.
    class Sha256
    {
        void * algorithm = nullptr;
        void * hash      = nullptr;

    public:

        Sha256 ();
       ~Sha256 ();

        Sha256 (const Sha256 & ) = delete;
        Sha256 & operator = (const Sha256 & ) = delete;

        void add (std::span< const std::uint8_t > bytes);

        /// 64 small hex letters. Only once.
        std::string finish ();
    };

    std::string compute_sha256 (std::span< const std::uint8_t > bytes);

    /// Only HTTPS, and only this repository.
    bool is_allowed_address (std::string_view address);

    struct Download_Result
    {
        enum class Status { done, cancelled, waits, failed };

        Status       status = Status::failed;
        int          http   = 0;                            // 0: GitHub was not reached
        std::int64_t until  = 0;                            // with `waits`: when GitHub takes questions again
    };

    /// Gets an address, which must be allowed. The sink returns false to stop. Waits for the network:
    /// call it from a worker.
    Download_Result download (const std::string & address, const std::function< bool (std::span< const std::uint8_t >) > & sink,
                              std::uint64_t most_bytes, std::stop_token stop = {});

}
