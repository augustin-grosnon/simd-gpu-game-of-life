# Setup Instructions

## **Windows Setup Instructions**

1. **Install Visual Studio Build Tools**

   * Download from [Visual Studio](https://visualstudio.microsoft.com/visual-cpp-build-tools/)
   * During installation, select **Desktop development with C++** workload.

2. **Install xmake**

   * Download from [xmake.io](https://xmake.io/)
   * Place the `xmake` executable inside your project repository or add it to your PATH.

3. **Configure the project with xmake**

   ```powershell
   .\xmake.exe f -p windows -a x64 -m release
   .\xmake.exe r game_of_life 10
   ```

## **Linux Setup Instructions**

1. **Install required tools and libraries**

   ```bash
   sudo apt update
   sudo apt install build-essential gcc xmake libglfw3-dev libglew-dev libtbb-dev libglm-dev
   ```

    or

    ```bash
    sudo dnf groupinstall "C Development Tools and Libraries"
    sudo dnf install gcc xmake glfw-devel glew-devel tbb-devel glm-devel
    ```

2. **Configure the project with xmake**

   ```bash
   xmake f -p linux -a x64 -m release
   xmake
   xmake r game_of_life 10
   ```
