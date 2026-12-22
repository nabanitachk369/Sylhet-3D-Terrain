# Sylhet 3D Terrain Generator

A 3D terrain visualization project inspired by the natural landscapes of Sylhet, Bangladesh. Developed using C++ and OpenGL.

## About the Project

Sylhet 3D Terrain Generator is a Computer Graphics project that visualizes the natural landscape of Sylhet through an interactive 3D environment.

## Technologies Used

- C++
- OpenGL
- GLFW
- GLAD
- GLM
- Visual Studio Code
- GCC Compiler

## Requirements

Before running the project, make sure you have:

- Visual Studio Code
- GCC/G++ compiler
- Required project dependencies

## VS Code Extensions

Install the following extensions from the VS Code Extensions Marketplace:

| Extension | Purpose |
|---|---|
| **C/C++ (Microsoft)** | C++ code support, IntelliSense, debugging and error detection |
| **C/C++ Extension Pack (Microsoft)** | Provides additional C/C++ development tools |
| **Code Runner** (Optional) | Quickly runs supported source files |
| **C/C++ Themes** (Optional) | Provides additional C/C++ syntax highlighting themes |

**Recommended:** Install C/C++ by Microsoft as the essential extension. The C/C++ Extension Pack is optional because it already includes the main C/C++ extension.

Note: Code Runner is not required. Use the integrated terminal and the project compilation command below rather than Code Runner for this OpenGL project.

## Installation and Setup

### Step 1: Install Visual Studio Code

Download VS Code:

https://code.visualstudio.com/

### Step 2: Install Required Extensions

1. Open VS Code.
2. Click the Extensions icon on the left sidebar.
3. Search for **C/C++**.
4. Install the extension published by Microsoft.
5. Install any optional extensions you prefer.

### Step 3: Clone the Repository

Open the VS Code integrated terminal using `Ctrl + ``.

Clone the repository:

```bash
git clone https://github.com/nabanitachk369/Sylhet-3D-Terrain.git
```

Navigate to the project directory:

```bash
cd Sylhet-3D-Terrain
```

### Step 4: Open the Project

Open the cloned project folder in VS Code.

Make sure all source files and dependency folders are available.

### Step 5: Compile and Run

Open the integrated terminal in VS Code and execute:

```bash
g++ main.cpp glad.c -I. -Idependencies -Ldependencies/GLFW -lglfw3 -lopengl32 -lgdi32 -luser32 -lshell32 -o terrain.exe; ./terrain.exe
```

This command:

1. Compiles the C++ source code.
2. Links the required graphics libraries.
3. Generates `terrain.exe`.
4. Runs the application.

**Important:** GCC/G++ and the required libraries must already be installed and configured in your system PATH. The VS Code integrated terminal is used for compiling and running.

## Project Structure

```text
Sylhet-3D-Terrain/
│
├── dependencies/
│   └── GLFW/
│
├── glad/
│
├── main.cpp
├── glad.c
├── README.md
└── terrain.exe
```

## Troubleshooting

**Compiler not found:** Make sure GCC/G++ is installed and accessible through PATH.

**GLFW linking errors:** Check that GLFW library files are available inside `dependencies/GLFW`.

**GLAD header errors:** Verify the GLAD header location and include paths.

**Application does not run:** Check compilation errors and make sure required DLL files are accessible.


## Project Information

| Category | Details |
|---|---|
| Project | Sylhet 3D Terrain Generator |
| Domain | Computer Graphics |
| Language | C++ |
| Graphics API | OpenGL |
| IDE | Visual Studio Code |
| Compiler | GCC |

---

*Developed as an academic Computer Graphics project, inspired by the natural beauty of Sylhet, Bangladesh.*
