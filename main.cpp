#include <SFML/Graphics.hpp>
#include <SFML/Audio.hpp>
#include <iostream>
#include <vector>
#include <string>
#include <cmath>
#include <cstdlib>
#include <ctime>
#include <algorithm>
#include <cstdint>

using namespace std;

enum class GameState {
    Menu,
    Credits,
    Playing,
    Paused,
    GameOver
};

struct Particle {
    sf::CircleShape shape;
    sf::Vector2f velocity;
    float lifetime;
    float maxLifetime;
};

struct Coin {
    sf::CircleShape outer;
    sf::CircleShape inner;
    float baseY;
    float bobOffset;
    bool collected;
};

struct FloatingPopup {
    sf::Text text;
    float lifetime;
    FloatingPopup(const sf::Font& font, const string& str, sf::Vector2f pos, sf::Color color)
        : text(font, str, 22), lifetime(0.9f) {
        text.setFillColor(color);
        text.setOutlineColor(sf::Color::Black);
        text.setOutlineThickness(2.f);
        text.setPosition(pos);
    }
};

// Procedural Sound Effect Generator (No external .wav files needed!)
sf::SoundBuffer createToneBuffer(float startFreq, float endFreq, float durationSec, float volume = 0.35f, bool squareWave = false) {
    const unsigned int sampleRate = 44100;
    size_t sampleCount = static_cast<size_t>(sampleRate * durationSec);
    vector<int16_t> samples(sampleCount);

    double phase = 0.0;
    for (size_t i = 0; i < sampleCount; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(sampleCount);
        float freq = startFreq + (endFreq - startFreq) * t;
        phase += 2.0 * 3.14159265359 * freq / sampleRate;

        float wave = squareWave ? (sin(phase) >= 0.0 ? 1.0f : -1.0f) : static_cast<float>(sin(phase));
        float envelope = 1.0f - t; // Smooth fade out
        samples[i] = static_cast<int16_t>(wave * envelope * volume * 32767.0f);
    }

    sf::SoundBuffer buffer;
    if (!buffer.loadFromSamples(samples.data(), samples.size(), 1, sampleRate, { sf::SoundChannel::Mono })) {
        cout << "Failed to generate sound buffer" << endl;
    }
    return buffer;
}

// Procedural Upbeat Chiptune Loop Generator
sf::SoundBuffer createMusicLoopBuffer() {
    const unsigned int sampleRate = 44100;
    // Catchy 16-beat arcade melody (frequencies in Hz)
    const float melody[] = {
        523.25f, 659.25f, 783.99f, 659.25f,
        587.33f, 739.99f, 880.00f, 739.99f,
        523.25f, 659.25f, 783.99f, 1046.50f,
        880.00f, 783.99f, 659.25f, 587.33f
    };
    const float bass[] = {
        130.81f, 130.81f, 164.81f, 164.81f,
        146.83f, 146.83f, 185.00f, 185.00f,
        130.81f, 130.81f, 164.81f, 164.81f,
        196.00f, 196.00f, 146.83f, 146.83f
    };

    const int numNotes = 16;
    const float noteDuration = 0.22f;
    const size_t samplesPerNote = static_cast<size_t>(sampleRate * noteDuration);
    vector<int16_t> samples(samplesPerNote * numNotes);

    double melPhase = 0.0;
    double bassPhase = 0.0;

    for (int n = 0; n < numNotes; ++n) {
        for (size_t i = 0; i < samplesPerNote; ++i) {
            float localT = static_cast<float>(i) / static_cast<float>(samplesPerNote);
            melPhase += 2.0 * 3.14159265359 * melody[n] / sampleRate;
            bassPhase += 2.0 * 3.14159265359 * bass[n] / sampleRate;

            float melWave = (sin(melPhase) >= 0.0 ? 0.12f : -0.12f) * (1.0f - localT * 0.6f);
            float bassWave = static_cast<float>(sin(bassPhase)) * 0.18f * (1.0f - localT * 0.4f);

            float mixed = melWave + bassWave;
            samples[n * samplesPerNote + i] = static_cast<int16_t>(mixed * 32767.0f);
        }
    }

    sf::SoundBuffer buffer;
    if (!buffer.loadFromSamples(samples.data(), samples.size(), 1, sampleRate, { sf::SoundChannel::Mono })) {
        cout << "Failed to generate music buffer" << endl;
    }
    return buffer;
}

int main() {
    srand(static_cast<unsigned>(time(nullptr)));

    // 1. Window Setup
    sf::RenderWindow window(sf::VideoMode({ 800, 600 }), "The Skating Champ - Pro Edition");
    window.setFramerateLimit(60);
    // 2. Synthesize Music & Sound Effects
    sf::SoundBuffer musicBuffer = createMusicLoopBuffer();
    sf::Sound bgMusic(musicBuffer);
    bgMusic.setLooping(true);
    bgMusic.setVolume(45.f);
    bgMusic.play();

    sf::SoundBuffer jumpBuffer = createToneBuffer(260.f, 540.f, 0.16f, 0.35f, false);
    sf::SoundBuffer flipBuffer = createToneBuffer(450.f, 920.f, 0.24f, 0.35f, true);
    sf::SoundBuffer coinBuffer = createToneBuffer(780.f, 1180.f, 0.12f, 0.30f, false);
    sf::SoundBuffer boostBuffer = createToneBuffer(300.f, 880.f, 0.32f, 0.35f, true);
    sf::SoundBuffer hitBuffer = createToneBuffer(220.f, 65.f, 0.35f, 0.45f, true);

    sf::Sound jumpSound(jumpBuffer);
    sf::Sound flipSound(flipBuffer);
    sf::Sound coinSound(coinBuffer);
    sf::Sound boostSound(boostBuffer);
    sf::Sound hitSound(hitBuffer);
    bool isMuted = false;

    // 3. Load Font
    sf::Font font;
    if (!font.openFromFile("C:/Windows/Fonts/arial.ttf")) {
        cout << "Failed to load font!" << endl;
    }

    // 4. Load Textures
    sf::Texture backgroundTexture, skaterTexture, coneTexture;
    if (!backgroundTexture.loadFromFile("Background.png")) cout << "Background.png not found" << endl;
    if (!skaterTexture.loadFromFile("skater.png")) cout << "skater.png not found" << endl;
    if (!coneTexture.loadFromFile("cone.png")) cout << "cone.png not found" << endl;

    // 5. Sprites, Scales & Centered Origin
    sf::Sprite backgroundSprite(backgroundTexture);
    sf::Sprite backgroundSprite2(backgroundTexture);
    sf::Sprite skaterSprite(skaterTexture);
    sf::Sprite coneSprite(coneTexture);

    backgroundSprite.setScale({ 1.0f, 1.0f });
    backgroundSprite2.setScale({ 1.0f, 1.0f });
    skaterSprite.setScale({ 0.35f, 0.35f });
    coneSprite.setScale({ 0.32f, 0.32f });

    sf::FloatRect skaterLocal = skaterSprite.getLocalBounds();
    skaterSprite.setOrigin({ skaterLocal.size.x / 2.f, skaterLocal.size.y / 2.f });

    // Speed Boost Pad & Dark Screen Overlay
    sf::RectangleShape boostPad({ 75.f, 12.f });
    boostPad.setFillColor(sf::Color(0, 230, 255));
    boostPad.setOutlineColor(sf::Color::White);
    boostPad.setOutlineThickness(2.f);

    sf::RectangleShape overlay({ 800.f, 600.f });
    overlay.setFillColor(sf::Color(0, 0, 0, 145));

    // 6. UI Text Elements
    sf::Text titleText(font, "THE SKATING CHAMP", 50);
    titleText.setFillColor(sf::Color(255, 220, 40));
    titleText.setOutlineColor(sf::Color::Black);
    titleText.setOutlineThickness(4.f);
    titleText.setPosition({ 135.f, 75.f });

    sf::Text subtitleText(font, "PRO STREET EDITION", 24);
    subtitleText.setFillColor(sf::Color(0, 230, 255));
    subtitleText.setOutlineColor(sf::Color::Black);
    subtitleText.setOutlineThickness(2.f);
    subtitleText.setPosition({ 275.f, 135.f });

    sf::Text menuInstructions(font,
        "Main Menu:\n"
        "  [ENTER] : Start Skating\n"
        "  [C]     : Created By\n"
        "  [M]     : Mute / Unmute Audio\n"
        "  [ESC]   : Exit Game\n\n"
        "In-Game Controls:\n"
        "  A / D or Left / Right : Move & Lean\n"
        "  Space / W / Up        : Jump (Press twice for 360 Flip!)\n"
        "  P                     : Pause Game", 21);
    menuInstructions.setFillColor(sf::Color::White);
    menuInstructions.setOutlineColor(sf::Color::Black);
    menuInstructions.setOutlineThickness(2.f);
    menuInstructions.setPosition({ 135.f, 195.f });

    // Created By Screen Text
    sf::Text creditsTitle(font, "CREATED BY", 48);
    creditsTitle.setFillColor(sf::Color(255, 220, 40));
    creditsTitle.setOutlineColor(sf::Color::Black);
    creditsTitle.setOutlineThickness(4.f);
    creditsTitle.setPosition({ 250.f, 110.f });

    sf::Text creditsList(font,
        "1. Mohsin\n\n"
        "2. Okasha\n\n"
        "3. Muhammad Sarim Hassan", 32);
    creditsList.setFillColor(sf::Color(0, 230, 255));
    creditsList.setOutlineColor(sf::Color::Black);
    creditsList.setOutlineThickness(3.f);
    creditsList.setPosition({ 210.f, 215.f });

    sf::Text creditsBackText(font, "Press [B] or [ESC] to Return to Menu", 22);
    creditsBackText.setFillColor(sf::Color::White);
    creditsBackText.setOutlineColor(sf::Color::Black);
    creditsBackText.setOutlineThickness(2.f);
    creditsBackText.setPosition({ 210.f, 440.f });

    sf::Text scoreText(font, "Score: 0", 26);
    scoreText.setFillColor(sf::Color::White);
    scoreText.setOutlineColor(sf::Color::Black);
    scoreText.setOutlineThickness(2.f);
    scoreText.setPosition({ 20.f, 12.f });

    sf::Text highScoreText(font, "Best: 0", 22);
    highScoreText.setFillColor(sf::Color(255, 220, 40));
    highScoreText.setOutlineColor(sf::Color::Black);
    highScoreText.setOutlineThickness(2.f);
    highScoreText.setPosition({ 20.f, 44.f });

    sf::Text comboText(font, "", 24);
    comboText.setFillColor(sf::Color(255, 160, 0));
    comboText.setOutlineColor(sf::Color::Black);
    comboText.setOutlineThickness(2.f);
    comboText.setPosition({ 330.f, 15.f });

    sf::Text livesText(font, "Lives: 3", 26);
    livesText.setFillColor(sf::Color::Green);
    livesText.setOutlineColor(sf::Color::Black);
    livesText.setOutlineThickness(2.f);
    livesText.setPosition({ 670.f, 12.f });

    sf::Text pauseText(font, "GAME PAUSED\n\nPress [P] to Resume\nPress [ESC] to Exit", 36);
    pauseText.setFillColor(sf::Color::White);
    pauseText.setOutlineColor(sf::Color::Black);
    pauseText.setOutlineThickness(3.f);
    pauseText.setPosition({ 235.f, 210.f });

    sf::Text gameOverText(font, "WIPEOUT! GAME OVER", 48);
    gameOverText.setFillColor(sf::Color(255, 70, 70));
    gameOverText.setOutlineColor(sf::Color::Black);
    gameOverText.setOutlineThickness(4.f);
    gameOverText.setPosition({ 145.f, 140.f });

    sf::Text finalScoreText(font, "Final Score: 0", 32);
    finalScoreText.setFillColor(sf::Color::Yellow);
    finalScoreText.setOutlineColor(sf::Color::Black);
    finalScoreText.setOutlineThickness(3.f);
    finalScoreText.setPosition({ 260.f, 225.f });

    sf::Text restartText(font, "Press [R] to Ride Again   |   Press [ESC] to Exit", 24);
    restartText.setFillColor(sf::Color::White);
    restartText.setOutlineColor(sf::Color::Black);
    restartText.setOutlineThickness(2.f);
    restartText.setPosition({ 145.f, 315.f });
    // 7. Game Variables & Physics
    GameState currentState = GameState::Menu;
    sf::Clock clock;

    const float groundY = 455.f;
    float moveSpeed = 360.f;
    float baseScrollSpeed = 200.f;
    float scrollSpeed = 200.f;
    const float maxSpeed = 600.f;          // CHANGED (was 400.f)
    const float startSpeed = 200.f;        // ADDED: speed when the score is 0
    const float speedPerPoint = 0.8f;      // ADDED: extra speed for every 1 point

    float velocityY = 0.f;
    const float gravity = 1150.f;
    const float jumpForce = -670.f;
    const float doubleJumpForce = -580.f;
    int jumpsRemaining = 2;
    float flipAngle = 0.f;
    bool isFlipping = false;

    int score = 0;
    int highScore = 0;
    int combo = 0;
    int lives = 3;
    float invincibleTimer = 0.f;
    float boostTimer = 0.f;
    float totalTime = 0.f;

    vector<Particle> particles;
    vector<Coin> coins;
    vector<FloatingPopup> popups;

    // Helper: Spawn Dust / Spark Particles
    auto spawnParticles = [&](sf::Vector2f origin, sf::Color color, int count, float speedScale) {
        for (int i = 0; i < count; i++) {
            Particle p;
            p.shape.setRadius(static_cast<float>(rand() % 4 + 2));
            p.shape.setFillColor(color);
            p.shape.setPosition(origin);
            float angle = ((rand() % 180) + 180) * 3.14159f / 180.f;
            float spd = (rand() % 120 + 40) * speedScale;
            p.velocity = { cos(angle) * spd, sin(angle) * spd };
            p.maxLifetime = 0.45f + (rand() % 25) / 100.f;
            p.lifetime = p.maxLifetime;
            particles.push_back(p);
        }
        };

    // Helper: Spawn an Arc of 3 Coins
    auto spawnCoinArc = [&](float startX) {
        float peakY = 260.f + static_cast<float>(rand() % 70);
        for (int i = 0; i < 3; i++) {
            Coin c;
            c.outer.setRadius(14.f);
            c.outer.setFillColor(sf::Color(255, 215, 0));
            c.outer.setOutlineColor(sf::Color(200, 130, 0));
            c.outer.setOutlineThickness(2.f);
            c.outer.setOrigin({ 14.f, 14.f });

            c.inner.setRadius(7.f);
            c.inner.setFillColor(sf::Color(255, 245, 150));
            c.inner.setOrigin({ 7.f, 7.f });

            float arcOffset = (i == 1) ? -35.f : 0.f;
            c.baseY = peakY + arcOffset;
            c.outer.setPosition({ startX + i * 55.f, c.baseY });
            c.inner.setPosition(c.outer.getPosition());
            c.bobOffset = i * 0.8f;
            c.collected = false;
            coins.push_back(c);
        }
        };
    // Helper: Reset Game State
    auto resetGame = [&]() {
        backgroundSprite.setPosition({ 0.f, 0.f });
        backgroundSprite2.setPosition({ 800.f, 0.f });
        backgroundSprite.setColor(sf::Color::White);
        backgroundSprite2.setColor(sf::Color::White);

        skaterSprite.setPosition({ 150.f, groundY });
        skaterSprite.setRotation(sf::degrees(0.f));
        coneSprite.setPosition({ 950.f, 465.f });
        boostPad.setPosition({ 1350.f, 502.f });

        velocityY = 0.f;
        jumpsRemaining = 2;
        flipAngle = 0.f;
        isFlipping = false;
        baseScrollSpeed = 200.f;
        scrollSpeed = 200.f;
        score = 0;
        combo = 0;
        lives = 3;
        invincibleTimer = 0.f;
        boostTimer = 0.f;

        particles.clear();
        coins.clear();
        popups.clear();
        spawnCoinArc(650.f);

        scoreText.setString("Score: 0");
        comboText.setString("");
        livesText.setString("Lives: 3");
        livesText.setFillColor(sf::Color::Green);
        };

    resetGame();

    // 8. Main Game Loop
    while (window.isOpen()) {
        float dt = clock.restart().asSeconds();
        if (dt > 0.05f) dt = 0.05f;
        totalTime += dt;

        // 9. Event Handling
        while (const auto event = window.pollEvent()) {
            if (event->is<sf::Event::Closed>()) {
                window.close();
            }

            if (const auto* keyPressed = event->getIf<sf::Event::KeyPressed>()) {
                // Global Mute Toggle (M)
                if (keyPressed->code == sf::Keyboard::Key::M) {
                    isMuted = !isMuted;
                    float vol = isMuted ? 0.f : 100.f;
                    bgMusic.setVolume(isMuted ? 0.f : 45.f);
                    jumpSound.setVolume(vol);
                    flipSound.setVolume(vol);
                    coinSound.setVolume(vol);
                    boostSound.setVolume(vol);
                    hitSound.setVolume(vol);
                }

                // Credits Screen Controls
                if (currentState == GameState::Credits) {
                    if (keyPressed->code == sf::Keyboard::Key::B || keyPressed->code == sf::Keyboard::Key::Escape) {
                        currentState = GameState::Menu;
                    }
                    continue;
                }

                // Global Exit Key (for Menu, Playing, Paused, GameOver)
                if (keyPressed->code == sf::Keyboard::Key::Escape) {
                    window.close();
                }

                if (currentState == GameState::Menu) {
                    if (keyPressed->code == sf::Keyboard::Key::Enter) {
                        resetGame();
                        currentState = GameState::Playing;
                    }
                    else if (keyPressed->code == sf::Keyboard::Key::C) {
                        currentState = GameState::Credits;
                    }
                }
                else if (currentState == GameState::Playing) {
                    if (keyPressed->code == sf::Keyboard::Key::P) {
                        currentState = GameState::Paused;
                        bgMusic.pause();
                    }
                    if (keyPressed->code == sf::Keyboard::Key::Space ||
                        keyPressed->code == sf::Keyboard::Key::Up ||
                        keyPressed->code == sf::Keyboard::Key::W) {
                        if (jumpsRemaining == 2) {
                            velocityY = jumpForce;
                            jumpsRemaining = 1;
                            jumpSound.play();
                            spawnParticles({ skaterSprite.getPosition().x, groundY + 45.f }, sf::Color(220, 220, 220), 10, 1.0f);
                        }
                        else if (jumpsRemaining == 1) {
                            velocityY = doubleJumpForce;
                            jumpsRemaining = 0;
                            isFlipping = true;
                            flipAngle = 0.f;
                            score += 25;
                            flipSound.play();
                            scoreText.setString("Score: " + to_string(score));
                            popups.emplace_back(font, "360 FLIP! +25", skaterSprite.getPosition() + sf::Vector2f(-30.f, -70.f), sf::Color::Cyan);
                            spawnParticles(skaterSprite.getPosition(), sf::Color::Cyan, 14, 1.3f);
                        }
                    }
                }
                else if (currentState == GameState::Paused) {
                    if (keyPressed->code == sf::Keyboard::Key::P) {
                        currentState = GameState::Playing;
                        bgMusic.play();
                    }
                }
                else if (currentState == GameState::GameOver) {
                    if (keyPressed->code == sf::Keyboard::Key::R) {
                        resetGame();
                        currentState = GameState::Playing;
                        bgMusic.play();
                    }
                }
            }
        }
        // 10. Active Gameplay Updates
        if (currentState == GameState::Playing) {
            baseScrollSpeed = startSpeed + score * speedPerPoint;          // ADDED: speed follows the score
            if (baseScrollSpeed > maxSpeed) baseScrollSpeed = maxSpeed;    // ADDED: never go past the top speed
            moveSpeed = 360.f + (baseScrollSpeed - startSpeed) * 0.5f;     // ADDED: skater also moves faster

            if (invincibleTimer > 0.f) invincibleTimer -= dt;
            if (boostTimer > 0.f) {
                boostTimer -= dt;
                scrollSpeed = baseScrollSpeed * 1.55f;
                if (rand() % 2 == 0) {
                    spawnParticles({ skaterSprite.getPosition().x - 20.f, skaterSprite.getPosition().y + 42.f }, sf::Color(0, 230, 255), 2, 0.8f);
                }
            }
            else {
                scrollSpeed = baseScrollSpeed;
            }

            // Dynamic Day -> Sunset -> Night Sky Tint based on Score
            int cyclePhase = (score / 150) % 3;
            sf::Color targetTint = sf::Color::White;
            if (cyclePhase == 1) targetTint = sf::Color(255, 195, 150);
            else if (cyclePhase == 2) targetTint = sf::Color(125, 145, 220);
            backgroundSprite.setColor(targetTint);
            backgroundSprite2.setColor(targetTint);

            // Infinite Scrolling Background
            backgroundSprite.move({ -scrollSpeed * 0.5f * dt, 0.f });
            backgroundSprite2.move({ -scrollSpeed * 0.5f * dt, 0.f });
            if (backgroundSprite.getPosition().x <= -800.f) {
                backgroundSprite.setPosition({ backgroundSprite2.getPosition().x + 800.f, 0.f });
            }
            if (backgroundSprite2.getPosition().x <= -800.f) {
                backgroundSprite2.setPosition({ backgroundSprite.getPosition().x + 800.f, 0.f });
            }

            // Horizontal Skater Controls + Subtle Lean Tilt
            sf::Vector2f pos = skaterSprite.getPosition();
            float leanAngle = 0.f;
            if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Left) || sf::Keyboard::isKeyPressed(sf::Keyboard::Key::A)) {
                pos.x -= moveSpeed * dt;
                leanAngle = -8.f;
            }
            if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Right) || sf::Keyboard::isKeyPressed(sf::Keyboard::Key::D)) {
                pos.x += moveSpeed * dt;
                leanAngle = 10.f;
            }
            if (pos.x < 60.f) pos.x = 60.f;
            if (pos.x > 720.f) pos.x = 720.f;

            // Gravity & Landing Detection
            bool wasInAir = (jumpsRemaining < 2);
            velocityY += gravity * dt;
            pos.y += velocityY * dt;

            if (pos.y >= groundY) {
                pos.y = groundY;
                velocityY = 0.f;
                if (wasInAir) {
                    spawnParticles({ pos.x, groundY + 45.f }, sf::Color(255, 220, 100), 8, 0.9f);
                }
                jumpsRemaining = 2;
                isFlipping = false;
                flipAngle = 0.f;
            }

            // 360 Flip Rotation Animation
            if (isFlipping) {
                flipAngle += 720.f * dt;
                if (flipAngle >= 360.f) {
                    flipAngle = 0.f;
                    isFlipping = false;
                }
            }

            float finalRotation = isFlipping ? flipAngle : leanAngle;
            skaterSprite.setPosition(pos);
            skaterSprite.setRotation(sf::degrees(finalRotation));

            // Move & Check Speed Boost Pad
            boostPad.move({ -scrollSpeed * dt, 0.f });
            if (boostPad.getPosition().x < -120.f) {
                boostPad.setPosition({ 1400.f + static_cast<float>(rand() % 400), 502.f });
            }
            if (skaterSprite.getGlobalBounds().findIntersection(boostPad.getGlobalBounds()).has_value() && jumpsRemaining == 2) {
                if (boostTimer <= 0.f) {
                    score += 15;
                    boostSound.play();
                    scoreText.setString("Score: " + to_string(score));
                    popups.emplace_back(font, "TURBO BOOST! +15", pos + sf::Vector2f(-40.f, -60.f), sf::Color(0, 230, 255));
                }
                boostTimer = 2.0f;
            }

            // Update & Collect Gold Coins
            sf::FloatRect skaterBounds = skaterSprite.getGlobalBounds();
            for (auto& c : coins) {
                if (c.collected) continue;
                c.outer.move({ -scrollSpeed * dt, 0.f });
                float bobY = c.baseY + sin(totalTime * 5.f + c.bobOffset) * 6.f;
                c.outer.setPosition({ c.outer.getPosition().x, bobY });
                c.inner.setPosition(c.outer.getPosition());

                if (skaterBounds.findIntersection(c.outer.getGlobalBounds()).has_value()) {
                    c.collected = true;
                    combo++;
                    coinSound.play();
                    int pts = 5 * min(combo, 5);
                    score += pts;
                    scoreText.setString("Score: " + to_string(score));
                    comboText.setString(combo > 1 ? "Combo x" + to_string(min(combo, 5)) + "!" : "");
                    popups.emplace_back(font, "+" + to_string(pts), c.outer.getPosition(), sf::Color::Yellow);
                    spawnParticles(c.outer.getPosition(), sf::Color::Yellow, 8, 1.0f);
                }
            }

            coins.erase(remove_if(coins.begin(), coins.end(), [](const Coin& c) {
                return c.collected || c.outer.getPosition().x < -40.f;
                }), coins.end());

            if (coins.empty()) {
                spawnCoinArc(850.f + static_cast<float>(rand() % 200));
            }
            // Move Obstacle Cone
            coneSprite.move({ -scrollSpeed * dt, 0.f });
            if (coneSprite.getPosition().x < -100.f) {
                coneSprite.setPosition({ 920.f + static_cast<float>(rand() % 220), 465.f });
                score += 10;
                // DELETED: the old line "if (baseScrollSpeed < maxSpeed) baseScrollSpeed += 4.f;" was here
                scoreText.setString("Score: " + to_string(score));
                popups.emplace_back(font, "+10", pos + sf::Vector2f(0.f, -55.f), sf::Color::White);
            }

            // Forgiving Cone Collision
            if (invincibleTimer <= 0.f) {
                sf::FloatRect skaterHitbox = skaterSprite.getGlobalBounds();
                skaterHitbox.position.x += 34.f;
                skaterHitbox.size.x -= 68.f;
                skaterHitbox.position.y += 25.f;
                skaterHitbox.size.y -= 40.f;

                sf::FloatRect coneHitbox = coneSprite.getGlobalBounds();
                coneHitbox.position.x += 26.f;
                coneHitbox.size.x -= 52.f;
                coneHitbox.position.y += 24.f;
                coneHitbox.size.y -= 32.f;

                if (skaterHitbox.findIntersection(coneHitbox).has_value()) {
                    lives--;
                    combo = 0;
                    comboText.setString("");
                    boostTimer = 0.f;
                    hitSound.play();
                    livesText.setString("Lives: " + to_string(lives));
                    if (lives == 1) livesText.setFillColor(sf::Color::Red);
                    else if (lives == 2) livesText.setFillColor(sf::Color::Yellow);

                    spawnParticles(pos, sf::Color(255, 80, 80), 18, 1.5f);
                    popups.emplace_back(font, "OUCH! -1 LIFE", pos + sf::Vector2f(-35.f, -65.f), sf::Color::Red);

                    if (lives <= 0) {
                        if (score > highScore) highScore = score;
                        highScoreText.setString("Best: " + to_string(highScore));
                        finalScoreText.setString("Final Score: " + to_string(score) + "   (Best: " + to_string(highScore) + ")");
                        currentState = GameState::GameOver;
                    }
                    else {
                        invincibleTimer = 1.6f;
                    }
                }
            }

            // Update Particles
            for (auto& p : particles) {
                p.lifetime -= dt;
                p.shape.move(p.velocity * dt);
                p.velocity.y += 300.f * dt;
                sf::Color col = p.shape.getFillColor();
                col.a = static_cast<uint8_t>(max(0.f, (p.lifetime / p.maxLifetime) * 255.f));
                p.shape.setFillColor(col);
            }
            particles.erase(remove_if(particles.begin(), particles.end(), [](const Particle& p) {
                return p.lifetime <= 0.f;
                }), particles.end());

            // Update Floating Popups
            for (auto& pop : popups) {
                pop.lifetime -= dt;
                pop.text.move({ 0.f, -45.f * dt });
            }
            popups.erase(remove_if(popups.begin(), popups.end(), [](const FloatingPopup& pop) {
                return pop.lifetime <= 0.f;
                }), popups.end());
        }

        // 11. Render Everything
        window.clear();
        window.draw(backgroundSprite);
        window.draw(backgroundSprite2);

        bool showSkater = true;
        if (currentState == GameState::Playing && invincibleTimer > 0.f) {
            showSkater = (static_cast<int>(invincibleTimer * 12) % 2 == 0);
        }

        if (currentState == GameState::Menu) {
            window.draw(skaterSprite);
            window.draw(overlay);
            window.draw(titleText);
            window.draw(subtitleText);
            window.draw(menuInstructions);
        }
        else if (currentState == GameState::Credits) {
            window.draw(skaterSprite);
            window.draw(overlay);
            window.draw(creditsTitle);
            window.draw(creditsList);
            window.draw(creditsBackText);
        }
        else {
            window.draw(boostPad);
            for (const auto& c : coins) {
                if (!c.collected) {
                    window.draw(c.outer);
                    window.draw(c.inner);
                }
            }
            window.draw(coneSprite);

            if (showSkater) {
                window.draw(skaterSprite);
            }

            for (const auto& p : particles) {
                window.draw(p.shape);
            }
            for (const auto& pop : popups) {
                window.draw(pop.text);
            }

            window.draw(scoreText);
            window.draw(highScoreText);
            window.draw(comboText);
            window.draw(livesText);

            if (currentState == GameState::Paused) {
                window.draw(overlay);
                window.draw(pauseText);
            }
            else if (currentState == GameState::GameOver) {
                window.draw(overlay);
                window.draw(gameOverText);
                window.draw(finalScoreText);
                window.draw(restartText);
            }
        }

        window.display();
    }

    return 0;
}