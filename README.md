# Asteroids Game  
**Agile Software Engineering Project**

## About
ASTEROIDS is a space arcade game developed using C++ and SFML, demonstrating object-oriented programming and practical software design patterns through interactive gameplay.

**Design Patterns:** Singleton, Factory, Strategy, Observer.

**Game features:**
- Spaceship combat and movement.
- Progressive levels and increasing difficulty.
- Multiple weapons and explosive bombs.
- Score tracking and reward systems.
- Collectible power-ups and rare Golden Mystery Boxes.
- Animated visual effects and sound feedback.

**Development team:**
- Fathy Ahmed — 192200211
- Abdullah Reda — 192200212
- Ahmed Ragab — 192200247
- Mohamed Mohsen — 192200233

Developed as an academic project for the Software Design Patterns course.

---

## Course Information
- **Course:** Agile Software Engineering  
- **Instructor:** Dr. Reham Mohamed  
- **Teaching Assistants:**  
  - Janna Ibrahim  
  - Doaa Ameen  

## Students
| Name | ID |
|---|---|
| Fathy Ahmed | 192200211 |
| Abdullah Reda | 192200212 |
| Ahmed Ragab | 192200247 |
| Mohamed Mohsen | 192200233 |

---

## Quick Start (players)
1. Download `release/Asteroids-FinalProject-Release-x64.zip` (or build it, see below) and extract the whole folder.
2. Double-click `ChessForRealThisTime.exe`. It runs from any folder and needs no Visual Studio.
3. Windows 10 or 11, 64-bit.

## Controls
| Key | Action |
|---|---|
| Up / Down, Enter | Menu: move the selection, choose (Start Game / Exit) |
| Esc (menu) | Quit |
| Left / Right | Rotate the ship |
| Up | Thrust forward |
| Down | Reverse thrust (move backward, weaker than Up) |
| Space | Fire the current weapon |
| 1 | Blaster (default) |
| 2 | Bomb weapon: Space destroys every asteroid on screen |
| Esc (in game) | Pause |
| Esc (paused) | Resume |
| M (paused) | Back to the main menu |

**HUD:** score (20 points per large asteroid, 50 per small one), level, bombs, current weapon.
**Bombs:** you start with 1; clearing a level gives +1 (max 5). A level-up banner shows at the start of each level.

## Building (developers)
1. Run `powershell -ExecutionPolicy Bypass -File tools\get_sfml.ps1` once (downloads the SFML 3.0.2 runtime DLLs into `sfml-bin\`).
2. Open `ChessForRealThisTime.sln` in Visual Studio, choose Debug or Release | x64, and build.
   The build copies `images\`, `sounds\` and the SFML DLLs next to the exe.
3. Run the automated tests (see `docs/TestReport.md`):
   - `powershell -ExecutionPolicy Bypass -File ChessForRealThisTime\tests\run_tests.ps1`
   - `powershell -ExecutionPolicy Bypass -File ChessForRealThisTime\tests\ui_smoke.ps1`
   - `powershell -ExecutionPolicy Bypass -File ChessForRealThisTime\tests\ui_gameplay.ps1`
4. Create the portable package: `powershell -ExecutionPolicy Bypass -File tools\package.ps1`

## Documents
- `docs/Report.md`: course report (design patterns, UML, implementation).
- `docs/TestReport.md`: test results, with PASS / FAIL / NOT TESTED for each feature.

---

## Project Overview
- **Project Name:** Asteroids Game  
- **Language:** C++  
- **Framework:** SFML  
- **Methodology:** Agile / Scrum  

A classic **Asteroids** arcade-style game implemented using **SFML**.  
The project follows Agile principles with defined epics, user stories, sprints, and technical documentation.

---

## Product Backlog

### Epic 1: Core Game Infrastructure
**User Story 1.1:** Game initialization  
- SFML window 1200x800  
- Load textures and assets  
- Initialize random seed  
- 60 FPS limit  
**Acceptance:** Window opens with assets loaded  

**User Story 1.2:** Smooth animations  
- Animation class  
- Multi-frame support  
- Configurable speed  
**Acceptance:** Sprites animate smoothly  

---

### Epic 2: Player Controls & Movement
**User Story 2.1:** Spaceship controls  
- Arrow keys + space  
- Rotation physics  
- Thrust and damping  
**Acceptance:** Responsive ship movement  

**User Story 2.2:** Screen wrapping  
- Edge detection  
- Teleport to opposite side  
**Acceptance:** Seamless wrapping  

---

### Epic 3: Combat System
**User Story 3.1:** Shooting bullets  
- Bullet entity  
- Directional movement  
- Off-screen cleanup  
**Acceptance:** Bullets fire correctly  

**User Story 3.2:** Collision feedback  
- Circular collision detection  
- Explosion animations  
**Acceptance:** Explosions on impact  

---

### Epic 4: Asteroid Mechanics
**User Story 4.1:** Random asteroid movement  
- Random velocity  
- Screen wrapping  
- 15 initial asteroids  

**User Story 4.2:** Asteroid splitting  
- Large asteroids split into small ones  

**User Story 4.3:** Continuous spawning  
- Random spawn chance per frame  

---

### Epic 5: Player Death & Respawn
**User Story 5.1:** Player collision handling  
- Explosion animation  
- Respawn at center  
- Reset velocity  

---

## Sprint Planning

### Sprint 1: Foundation
**Goal:** Core infrastructure  
- Stories: 1.1, 1.2  
**Done When:**  
- Window renders  
- Sprites animate  
- No animation memory leaks  

### Sprint 2: Player Mechanics
**Goal:** Ship controls  
- Stories: 2.1, 2.2  
**Done When:**  
- Controls responsive  
- Screen wrapping works  

### Sprint 3: Combat System
**Goal:** Shooting and collisions  
- Stories: 3.1, 3.2, 4.1  
**Done When:**  
- Bullets destroy asteroids  
- Explosions display  

### Sprint 4: Advanced Features
**Goal:** Gameplay loop polish  
- Stories: 4.2, 4.3, 5.1  
**Done When:**  
- Asteroids split  
- Player respawns  
- Game loop stable  

---

## Technical Architecture

### Animation System
- Frame-based sprite animation  
- Configurable speed  
- End detection for explosions  

### Collision Detection
- Circular bounding boxes  
- Formula:  
