// shore_parts — what Pulka's places of the "horizon" look share
// (activity/shore_home): a game's banner as the sky, its cover, a button that
// says its key.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include <aurore.hpp>

#include "action/library_icons.hpp"
#include "view/horizon_home.hpp"
#include "view/horizon_scene.hpp"

namespace shore_parts
{

// The main screen, known once it is there: its first place is made before.
using Home = std::shared_ptr<horizon_home::HorizonHome*>;

// One of its places while it is shown.
class Place
{
  public:
    virtual ~Place() = default;
    // What it says read again, its views kept.
    virtual void refresh() = 0;
};

constexpr float PILL = 52;   // a button's height

// A game's cover as the console has it (a JPEG: installed_flow::Game::icon), else a server's, the
// title database's or Nlib API's: 256 px at most.
using Bytes = std::shared_ptr<const std::vector<uint8_t>>;
void cover_of(uint64_t game_id, const Bytes& own, library_icons::Done done);

// A game's banner in the sky of a scene, once the choice rests on it: asked a moment later, and
// only the last one's shown. A game without one has the landscape.
class Sky
{
  public:
    // `changed`: what is over it wears the night, or not any more (Scene::night).
    Sky(horizon_scene::Scene& scene, float shore, std::function<void()> changed);
    ~Sky();

    // `server_url`: its server's own picture, "" none. 0: the landscape.
    void show(uint64_t game_id, const std::string& server_url = "");

  private:
    void ask(uint64_t game_id, const std::string& server_url);
    void put(const library_icons::Picture& picture);

    horizon_scene::Scene& scene;
    float                 shore;
    std::function<void()> changed;
    uint64_t              shown = 0;
    bool                  first = true;
    bool                  late  = false;   // the banner asked has not come yet
    std::shared_ptr<int>  asked = std::make_shared<int>(0);
};

// `run`, once `ms` passed without another call of the same one.
class Later
{
  public:
    explicit Later(int ms) : wait(ms) {}
    ~Later() { this->cancel(); }
    void run(std::function<void()> what);
    void cancel();

  private:
    int                  wait;
    std::shared_ptr<int> turn = std::make_shared<int>(0);
};

// Something a button of the console does here, said in the sky for a finger: the key, then what it
// does. It takes no focus.
class KeyPill : public aurore::Box
{
  public:
    KeyPill(aurore::ControllerButton key, std::function<void()> run);
    void set(const std::string& text);
    // In a narrow place: its words get smaller rather than have it leave.
    void fit();

  private:
    aurore::Label* words = nullptr;
};

// What A does first on a screen, or the choice that stands: filled with the text's ink, as the pill
// of the place shown at the top. `icon` "": none. Its words are the last of its children.
aurore::Box* filled(const std::string& id, const std::string& icon, const std::string& text, std::function<void()> run, float height = PILL);

// A square with a game's cover, on the well until it came.
class Cover : public aurore::Box
{
  public:
    Cover(float side, float radius);
    ~Cover() override;
    void show_game(uint64_t game_id, const Bytes& own = nullptr);
    // One of a server's address, from the cache, before the others.
    void show_cached(const std::string& url, uint64_t game_id);

  private:
    void put(const library_icons::Picture& picture);

    aurore::View*        empty = nullptr;
    aurore::Image*       image = nullptr;
    std::shared_ptr<int> asked = std::make_shared<int>(0);
};

// The SD card: what is on it, then what would come.
class RoomBar : public aurore::View
{
  public:
    RoomBar();
    // Shares of the card, 0 to 1.
    void set(float is_used, float would_come);
    void draw(NVGcontext* vg, float x, float y, float width, float height, aurore::Style style, aurore::FrameContext* ctx) override;

  private:
    float used = 0, comes = 0;
    bool  over = false;
};

}   // namespace shore_parts
