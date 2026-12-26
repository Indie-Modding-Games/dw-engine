#pragma once

#include <AmbienceMoment.hpp>
#include <AudioClip.hpp>
#include <CoreError.hpp>
#include <FileSystem.hpp>
#include <VirtualFileSystem.hpp>

#include <condition_variable>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace dwe::app {

// The ambience's clips, read and decoded on a thread of its own so no map waits for them: the
// thread starts with the first sound asked for. A clip nobody asks for in a while is let go.
class ClipLoader {
public:
  // files must outlive the loader. Every file is opened by the game's thread, and only its reading
  // and decoding are the worker's.
  explicit ClipLoader(const assets::VirtualFileSystem& files) : files_{&files} {}
  ~ClipLoader();
  ClipLoader(const ClipLoader&) = delete;
  ClipLoader& operator=(const ClipLoader&) = delete;
  ClipLoader(ClipLoader&&) = delete;
  ClipLoader& operator=(ClipLoader&&) = delete;

  // Whether a sound can play; the first question starts loading it. A sound that cannot be read is
  // Missing, with one warning.
  [[nodiscard]] game::ambience::ClipState state(const std::string& file);
  // A Ready sound's clip, or nullptr.
  [[nodiscard]] std::shared_ptr<const audio::Clip> clip(const std::string& file) const;

  // Takes what the worker finished and lets go of the clips not asked for in a while.
  void update(double seconds);
  // Lets go of every clip and forgets what was asked for.
  void clear();
  [[nodiscard]] std::size_t clipCount() const { return entries_.size(); }

private:
  struct Job {
    std::string file;
    std::string extension;
    std::unique_ptr<assets::FileReader> reader;
  };
  struct Done {
    std::string file;
    core::Result<std::shared_ptr<const audio::Clip>> clip;
  };
  struct Entry {
    game::ambience::ClipState state = game::ambience::ClipState::Loading;
    std::shared_ptr<const audio::Clip> clip;
    double unused = 0.0;
  };
  // What both threads touch, under the mutex.
  struct Shared {
    std::mutex mutex;
    std::condition_variable_any wake;
    std::vector<Job> jobs;
    std::vector<Done> done;
  };

  void work(const std::stop_token& stop);

  const assets::VirtualFileSystem* files_;
  std::map<std::string, Entry, std::less<>> entries_;
  Shared shared_;
  // Last, so it ends before what it uses.
  std::jthread worker_;
};

} // namespace dwe::app
