#ifndef CORE_CLEANUP_SECURE_DELETE_H
#define CORE_CLEANUP_SECURE_DELETE_H

#include <string>
#include <cstddef>

struct SecureDeleteOptions {
    int passes = 1;        // number of overwrite passes
    bool verify = false;   // verify random pattern by rereading
    bool useRandom = true; // use random pattern, otherwise zeros
};

enum class SecureDeleteProfile {
    Clear, // One pass overwrite (logical clear)
    Purge  // Multiple passes + verify (stronger logical purge)
};

// Populate options according to NIST-like presets
inline SecureDeleteOptions secure_delete_preset(SecureDeleteProfile p) {
    SecureDeleteOptions o;
    switch (p) {
    case SecureDeleteProfile::Clear:
        o.passes = 1;
        o.useRandom = false;
        o.verify = false;
        break;
    case SecureDeleteProfile::Purge:
        o.passes = 3;
        o.useRandom = true;
        o.verify = true;
        break;
    }
    return o;
}

// Overwrite file contents and remove entry (best-effort). Returns true if succeeded.
bool secure_delete_file(const std::string& path, const SecureDeleteOptions& opts, std::string* error = nullptr);

#endif
