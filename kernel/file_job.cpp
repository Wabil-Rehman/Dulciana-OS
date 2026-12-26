// ============================================================================
// Dulciana OS - File Jobs Implementation
// ============================================================================
#include "file_job.h"
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <thread>
#include <vector>

namespace fs = std::filesystem;

namespace {

const int STEPS = 20;   // progress moves in steps of 5 %

void waitOneStep(double seconds) {
    if (seconds > 0) std::this_thread::sleep_for(std::chrono::duration<double>(seconds / STEPS));
}

FileJobResult fail(const std::string& why) { return {false, why}; }

// Writes to a ".part" file first. If the process is killed half way, the real
// name never shows up with half a file behind it.
FileJobResult writeFrom(std::istream& in, uintmax_t size, const std::string& target,
                        double seconds, const std::function<void(int)>& onProgress) {
    const std::string part = target + ".part";
    std::error_code ec;
    {
        std::ofstream out(part, std::ios::binary | std::ios::trunc);
        if (!out) return fail("Cannot write to " + target);
        std::vector<char> buffer(64 * 1024);
        uintmax_t done = 0;
        for (int step = 1; step <= STEPS; step++) {
            const uintmax_t goal = size * step / STEPS;
            while (done < goal && in) {
                in.read(buffer.data(), (std::streamsize)std::min<uintmax_t>(buffer.size(), goal - done));
                if (in.gcount() <= 0) break;
                out.write(buffer.data(), in.gcount());
                done += (uintmax_t)in.gcount();
            }
            waitOneStep(seconds);
            onProgress(step * 100 / STEPS);
        }
        out.flush();
        if (!out || done != size) {
            out.close();
            fs::remove(part, ec);
            return fail(done != size ? "The source file could not be read completely" : "The disk is full");
        }
    }
    fs::rename(part, target, ec);
    if (ec) {
        std::error_code ignored;
        fs::remove(part, ignored);
        return fail("Cannot create " + target + ": " + ec.message());
    }
    return {true, ""};
}

FileJobResult copyFile(const FileJob& job, double seconds, const std::function<void(int)>& onProgress) {
    std::error_code ec;
    if (!fs::is_regular_file(job.source, ec)) return fail("Source file not found");
    if (fs::equivalent(job.source, job.target, ec)) return fail("Source and destination are the same file");
    const uintmax_t size = fs::file_size(job.source, ec);
    std::ifstream in(job.source, std::ios::binary);
    if (ec || !in) return fail("Cannot read " + job.source);
    return writeFrom(in, size, job.target, seconds, onProgress);
}

} // namespace

FileJobResult runFileJob(const FileJob& job, double seconds,
                         const std::function<void(int)>& onProgress) {
    std::error_code ec;
    if (job.verb == "create") {
        std::istringstream in(job.content, std::ios::binary);
        FileJobResult r = writeFrom(in, job.content.size(), job.target, seconds, onProgress);
        if (r.ok) r.message = "Created " + job.target;
        return r;
    }
    if (job.verb == "copy") {
        FileJobResult r = copyFile(job, seconds, onProgress);
        if (r.ok) r.message = "Copied to " + job.target;
        return r;
    }
    if (job.verb == "move" || job.verb == "delete") {
        if (!fs::exists(job.source, ec)) return fail("File not found");
        for (int step = 1; step < STEPS; step++) {
            waitOneStep(seconds);
            onProgress(step * 100 / STEPS);
        }
        if (job.verb == "delete") {
            if (!fs::remove(job.source, ec)) return fail("Cannot delete: " + ec.message());
        } else {
            fs::rename(job.source, job.target, ec);
            if (ec == std::errc::cross_device_link) {   // another disk: copy, then delete
                FileJobResult r = copyFile(job, 0, [](int) {});
                if (!r.ok) return r;
                fs::remove(job.source, ec);
            }
            if (ec) return fail("Cannot move: " + ec.message());
        }
        onProgress(100);
        return {true, (job.verb == "delete" ? "Deleted " + job.source : "Moved to " + job.target)};
    }
    return fail("Unknown job '" + job.verb + "'");
}
