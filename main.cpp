#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <cstdlib>
#include <ctime>
#include <algorithm>
#include <queue> // 用于连通性检测

// 读取着色器
std::string loadShaderSource(const char* filepath) {
    std::string content;
    std::ifstream fileStream(filepath, std::ios::in);
    if (!fileStream.is_open()) return "";
    std::stringstream sstr;
    sstr << fileStream.rdbuf();
    fileStream.close();
    return sstr.str();
}

// 相机参数
glm::vec3 cameraPos = glm::vec3(0.0f, 0.5f, 0.0f);
glm::vec3 cameraFront = glm::vec3(0.0f, 0.0f, -1.0f);
glm::vec3 cameraUp = glm::vec3(0.0f, 1.0f, 0.0f);

float deltaTime = 0.0f;
float lastFrame = 0.0f;

float yaw = -90.0f;
float pitch = 0.0f;
float lastX = 1280.0f / 2.0f;
float lastY = 720.0f / 2.0f;
bool firstMouse = true;

// 地图常量
const int MAP_SIZE = 21;
const float GRID_SIZE = 2.0f;
const float WORLD_HALF = (MAP_SIZE * GRID_SIZE) / 2.0f;
int map[MAP_SIZE][MAP_SIZE];
float heightMap[MAP_SIZE][MAP_SIZE] = { 0.0f };

// 生成迷宫
void generateMaze(int x, int z) {
    map[x][z] = 0;
    int dirs[4][2] = { {0,2},{0,-2},{2,0},{-2,0} };
    for (int i = 0; i < 4; i++) {
        int r = rand() % 4;
        std::swap(dirs[i], dirs[r]);
    }
    for (int i = 0; i < 4; i++) {
        int nx = x + dirs[i][0];
        int nz = z + dirs[i][1];
        if (nx > 0 && nx < MAP_SIZE - 1 && nz > 0 && nz < MAP_SIZE - 1 && map[nx][nz] == 1) {
            map[x + dirs[i][0] / 2][z + dirs[i][1] / 2] = 0;
            generateMaze(nx, nz);
        }
    }
}

// 洪水填充：剔除不可达的孤岛
void pruneUnreachable() {
    bool visited[MAP_SIZE][MAP_SIZE] = { false };
    std::queue<std::pair<int, int>> q;

    q.push({ 10, 10 });
    visited[10][10] = true;

    int dirs[4][2] = { {1,0},{-1,0},{0,1},{0,-1} };
    while (!q.empty()) {
        std::pair<int, int> current = q.front();
        int cx = current.first;
        int cz = current.second;
        q.pop();

        for (int i = 0; i < 4; i++) {
            int nx = cx + dirs[i][0];
            int nz = cz + dirs[i][1];
            if (nx >= 0 && nx < MAP_SIZE && nz >= 0 && nz < MAP_SIZE && !visited[nx][nz] && map[nx][nz] == 0) {
                visited[nx][nz] = true;
                q.push({ nx, nz });
            }
        }
    }

    for (int i = 0; i < MAP_SIZE; i++) {
        for (int j = 0; j < MAP_SIZE; j++) {
            if (map[i][j] == 0 && !visited[i][j]) {
                map[i][j] = 1;
            }
        }
    }
}

void generateRandomMap() {
    srand((unsigned)time(NULL));
    for (int i = 0; i < MAP_SIZE; i++)
        for (int j = 0; j < MAP_SIZE; j++) {
            map[i][j] = 1;
            heightMap[i][j] = 0.0f;
        }

    generateMaze(1, 1);

    for (int k = 0; k < 30; k++) {
        int rx = rand() % (MAP_SIZE - 2) + 1;
        int rz = rand() % (MAP_SIZE - 2) + 1;
        map[rx][rz] = 0;
    }

    // 强行挖空出生点
    for (int i = 9; i <= 11; i++)
        for (int j = 9; j <= 11; j++)
            map[i][j] = 0;

    pruneUnreachable();

    // 设定平缓坡道区域 (在出生点正前方)
    for (int j = 5; j <= 9; j++) {
        map[10][j] = 0;
        heightMap[10][j] = (j - 5) * 0.35f;
    }

    cameraPos = glm::vec3(10 * GRID_SIZE - WORLD_HALF + GRID_SIZE / 2, 0.5f, 10 * GRID_SIZE - WORLD_HALF + GRID_SIZE / 2);
}

// 碰撞检测
bool checkCollision(float px, float pz) {
    float radius = 0.35f;
    int minX = (int)((px - radius + WORLD_HALF) / GRID_SIZE);
    int maxX = (int)((px + radius + WORLD_HALF) / GRID_SIZE);
    int minZ = (int)((pz - radius + WORLD_HALF) / GRID_SIZE);
    int maxZ = (int)((pz + radius + WORLD_HALF) / GRID_SIZE);

    for (int x = minX; x <= maxX; ++x) {
        for (int z = minZ; z <= maxZ; ++z) {
            if (x < 0 || x >= MAP_SIZE || z < 0 || z >= MAP_SIZE || map[x][z] == 1) {
                float cellCenterX = x * GRID_SIZE - WORLD_HALF + GRID_SIZE / 2.0f;
                float cellCenterZ = z * GRID_SIZE - WORLD_HALF + GRID_SIZE / 2.0f;
                float halfSize = GRID_SIZE / 2.0f;

                float closestX = std::max(cellCenterX - halfSize, std::min(px, cellCenterX + halfSize));
                float closestZ = std::max(cellCenterZ - halfSize, std::min(pz, cellCenterZ + halfSize));

                float dx = px - closestX;
                float dz = pz - closestZ;
                if (dx * dx + dz * dz < radius * radius) {
                    return true;
                }
            }
        }
    }
    return false;
}

float getFloorHeight(glm::vec3 pos) {
    int gridX = (int)((pos.x + WORLD_HALF) / GRID_SIZE);
    int gridZ = (int)((pos.z + WORLD_HALF) / GRID_SIZE);
    if (gridX >= 0 && gridX < MAP_SIZE && gridZ >= 0 && gridZ < MAP_SIZE) {
        return heightMap[gridX][gridZ];
    }
    return 0.0f;
}

void mouse_callback(GLFWwindow* window, double xposIn, double yposIn) {
    float xpos = static_cast<float>(xposIn);
    float ypos = static_cast<float>(yposIn);
    if (firstMouse) { lastX = xpos; lastY = ypos; firstMouse = false; }
    float xoffset = xpos - lastX;
    float yoffset = lastY - ypos;
    lastX = xpos; lastY = ypos;
    float sensitivity = 0.1f;
    xoffset *= sensitivity; yoffset *= sensitivity;
    yaw += xoffset; pitch += yoffset;
    if (pitch > 89.0f) pitch = 89.0f;
    if (pitch < -89.0f) pitch = -89.0f;
    glm::vec3 front;
    front.x = cos(glm::radians(yaw)) * cos(glm::radians(pitch));
    front.y = sin(glm::radians(pitch));
    front.z = sin(glm::radians(yaw)) * cos(glm::radians(pitch));
    cameraFront = glm::normalize(front);
}

void processInput(GLFWwindow* window) {
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
        glfwSetWindowShouldClose(window, true);

    if (glfwGetKey(window, GLFW_KEY_R) == GLFW_PRESS) {
        cameraPos = glm::vec3(10 * GRID_SIZE - WORLD_HALF + GRID_SIZE / 2, 0.5f, 10 * GRID_SIZE - WORLD_HALF + GRID_SIZE / 2);
    }

    float cameraSpeed = 4.0f * deltaTime;
    glm::vec3 moveDir = glm::vec3(0.0f);
    glm::vec3 frontH = glm::normalize(glm::vec3(cameraFront.x, 0.0f, cameraFront.z));
    glm::vec3 rightH = glm::normalize(glm::cross(frontH, cameraUp));

    if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) moveDir += frontH;
    if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) moveDir -= frontH;
    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) moveDir -= rightH;
    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) moveDir += rightH;

    if (glm::length(moveDir) > 0.0f) {
        moveDir = glm::normalize(moveDir) * cameraSpeed;

        float nextX = cameraPos.x + moveDir.x;
        float nextZ = cameraPos.z + moveDir.z;

        if (!checkCollision(nextX, cameraPos.z)) {
            cameraPos.x = nextX;
        }
        if (!checkCollision(cameraPos.x, nextZ)) {
            cameraPos.z = nextZ;
        }
    }
    cameraPos.y = getFloorHeight(cameraPos) + 0.5f;
}

int main() {
    glfwInit();
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(1280, 720, "Backrooms Project", NULL, NULL);
    glfwMakeContextCurrent(window);

    glfwFocusWindow(window);
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
    glfwSetCursorPosCallback(window, mouse_callback);

    gladLoadGL();

    std::string vStr = loadShaderSource("shaders/basic.vert");
    std::string fStr = loadShaderSource("shaders/basic.frag");
    const char* vSource = vStr.c_str();
    const char* fSource = fStr.c_str();

    unsigned int vs = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vs, 1, &vSource, NULL); glCompileShader(vs);
    unsigned int fs = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(fs, 1, &fSource, NULL); glCompileShader(fs);

    unsigned int shaderProgram = glCreateProgram();
    glAttachShader(shaderProgram, vs); glAttachShader(shaderProgram, fs); glLinkProgram(shaderProgram);

    float vertices[] = {
        -0.5f, -0.5f, -0.5f,  0.0f,  0.0f, -1.0f,  0.0f, 0.0f, 0.5f, -0.5f, -0.5f,  0.0f,  0.0f, -1.0f,  1.0f, 0.0f, 0.5f,  0.5f, -0.5f,  0.0f,  0.0f, -1.0f,  1.0f, 1.0f, 0.5f,  0.5f, -0.5f,  0.0f,  0.0f, -1.0f,  1.0f, 1.0f, -0.5f,  0.5f, -0.5f,  0.0f,  0.0f, -1.0f,  0.0f, 1.0f, -0.5f, -0.5f, -0.5f,  0.0f,  0.0f, -1.0f,  0.0f, 0.0f,
        -0.5f, -0.5f,  0.5f,  0.0f,  0.0f,  1.0f,  0.0f, 0.0f, 0.5f, -0.5f,  0.5f,  0.0f,  0.0f,  1.0f,  1.0f, 0.0f, 0.5f,  0.5f,  0.5f,  0.0f,  0.0f,  1.0f,  1.0f, 1.0f, 0.5f,  0.5f,  0.5f,  0.0f,  0.0f,  1.0f,  1.0f, 1.0f, -0.5f,  0.5f,  0.5f,  0.0f,  0.0f,  1.0f,  0.0f, 1.0f, -0.5f, -0.5f,  0.5f,  0.0f,  0.0f,  1.0f,  0.0f, 0.0f,
        -0.5f,  0.5f,  0.5f, -1.0f,  0.0f,  0.0f,  1.0f, 0.0f, -0.5f,  0.5f, -0.5f, -1.0f,  0.0f,  0.0f,  1.0f, 1.0f, -0.5f, -0.5f, -0.5f, -1.0f,  0.0f,  0.0f,  0.0f, 1.0f, -0.5f, -0.5f, -0.5f, -1.0f,  0.0f,  0.0f,  0.0f, 1.0f, -0.5f, -0.5f,  0.5f, -1.0f,  0.0f,  0.0f,  0.0f, 0.0f, -0.5f,  0.5f,  0.5f, -1.0f,  0.0f,  0.0f,  1.0f, 0.0f,
         0.5f,  0.5f,  0.5f,  1.0f,  0.0f,  0.0f,  1.0f, 0.0f, 0.5f,  0.5f, -0.5f,  1.0f,  0.0f,  0.0f,  1.0f, 1.0f, 0.5f, -0.5f, -0.5f,  1.0f,  0.0f,  0.0f,  0.0f, 1.0f, 0.5f, -0.5f, -0.5f,  1.0f,  0.0f,  0.0f,  0.0f, 1.0f, 0.5f, -0.5f,  0.5f,  1.0f,  0.0f,  0.0f,  0.0f, 0.0f, 0.5f,  0.5f,  0.5f,  1.0f,  0.0f,  0.0f,  1.0f, 0.0f,
        -0.5f, -0.5f, -0.5f,  0.0f, -1.0f,  0.0f,  0.0f, 1.0f, 0.5f, -0.5f, -0.5f,  0.0f, -1.0f,  0.0f,  1.0f, 1.0f, 0.5f, -0.5f,  0.5f,  0.0f, -1.0f,  0.0f,  1.0f, 0.0f, 0.5f, -0.5f,  0.5f,  0.0f, -1.0f,  0.0f,  1.0f, 0.0f, -0.5f, -0.5f,  0.5f,  0.0f, -1.0f,  0.0f,  0.0f, 0.0f, -0.5f, -0.5f, -0.5f,  0.0f, -1.0f,  0.0f,  0.0f, 1.0f,
        -0.5f,  0.5f, -0.5f,  0.0f,  1.0f,  0.0f,  0.0f, 1.0f, 0.5f,  0.5f, -0.5f,  0.0f,  1.0f,  0.0f,  1.0f, 1.0f, 0.5f,  0.5f,  0.5f,  0.0f,  1.0f,  0.0f,  1.0f, 0.0f, 0.5f,  0.5f,  0.5f,  0.0f,  1.0f,  0.0f,  1.0f, 0.0f, -0.5f,  0.5f,  0.5f,  0.0f,  1.0f,  0.0f,  0.0f, 0.0f, -0.5f,  0.5f, -0.5f,  0.0f,  1.0f,  0.0f,  0.0f, 1.0f
    };

    unsigned int VBO, VAO;
    glGenVertexArrays(1, &VAO); glGenBuffers(1, &VBO);
    glBindVertexArray(VAO); glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)0); glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(3 * sizeof(float))); glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(6 * sizeof(float))); glEnableVertexAttribArray(2);
    glEnable(GL_DEPTH_TEST);

    const int TW = 256, TH = 256;
    unsigned char* texData = new unsigned char[TW * TH * 3];
    for (int y = 0; y < TH; y++) {
        for (int x = 0; x < TW; x++) {
            int i = (y * TW + x) * 3;
            float r = 0.85f, g = 0.8f, b = 0.45f;
            if (x % 16 < 2) { r *= 0.8f; g *= 0.8f; b *= 0.8f; }
            if ((x * 13 + y * 7) % 7 == 0) { r -= 0.05f; g -= 0.05f; b -= 0.05f; }
            texData[i] = (unsigned char)(r * 255.0f); texData[i + 1] = (unsigned char)(g * 255.0f); texData[i + 2] = (unsigned char)(b * 255.0f);
        }
    }
    unsigned int texture;
    glGenTextures(1, &texture); glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, TW, TH, 0, GL_RGB, GL_UNSIGNED_BYTE, texData);
    glGenerateMipmap(GL_TEXTURE_2D);
    delete[] texData;

    generateRandomMap();

    while (!glfwWindowShouldClose(window)) {
        float currentFrame = glfwGetTime();
        deltaTime = currentFrame - lastFrame;
        lastFrame = currentFrame;
        processInput(window);

        glClearColor(0.4f, 0.35f, 0.2f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glUseProgram(shaderProgram);
        glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, texture);
        glUniform1i(glGetUniformLocation(shaderProgram, "ourTexture"), 0);

        glm::mat4 projection = glm::perspective(glm::radians(65.0f), 1280.0f / 720.0f, 0.1f, 100.0f);
        glm::mat4 view = glm::lookAt(cameraPos, cameraPos + cameraFront, cameraUp);
        glUniformMatrix4fv(glGetUniformLocation(shaderProgram, "projection"), 1, GL_FALSE, glm::value_ptr(projection));
        glUniformMatrix4fv(glGetUniformLocation(shaderProgram, "view"), 1, GL_FALSE, glm::value_ptr(view));
        glUniform3f(glGetUniformLocation(shaderProgram, "viewPos"), cameraPos.x, cameraPos.y, cameraPos.z);

        float flicker = 0.85f + 0.15f * sin(currentFrame * 10.0f) * sin(currentFrame * 3.0f);
        glUniform3f(glGetUniformLocation(shaderProgram, "lightPos[0]"), 0.0f, 2.5f, 0.0f);
        glUniform3f(glGetUniformLocation(shaderProgram, "lightColor[0]"), 1.0f * flicker, 1.0f * flicker, 0.8f * flicker);
        glUniform3f(glGetUniformLocation(shaderProgram, "lightPos[1]"), 10.0f, 2.5f, 10.0f);
        glUniform3f(glGetUniformLocation(shaderProgram, "lightColor[1]"), 1.0f, 1.0f, 0.8f);

        glBindVertexArray(VAO);

        // 渲染迷宫
        for (int i = 0; i < MAP_SIZE; i++) {
            for (int j = 0; j < MAP_SIZE; j++) {
                float h = heightMap[i][j];
                float worldX = i * GRID_SIZE - WORLD_HALF + GRID_SIZE / 2.0f;
                float worldZ = j * GRID_SIZE - WORLD_HALF + GRID_SIZE / 2.0f;

                if (map[i][j] == 1) {
                    glm::mat4 model = glm::mat4(1.0f);
                    // 【终极防镂空修改】：将墙壁变成贯穿天地的粗大实心柱
                    model = glm::translate(model, glm::vec3(worldX, 5.0f, worldZ));
                    model = glm::scale(model, glm::vec3(GRID_SIZE, 30.0f, GRID_SIZE));
                    glUniformMatrix4fv(glGetUniformLocation(shaderProgram, "model"), 1, GL_FALSE, glm::value_ptr(model));
                    glDrawArrays(GL_TRIANGLES, 0, 36);
                }
                else if (map[i][j] == 0) {
                    // 地面
                    glm::mat4 modelFloor = glm::mat4(1.0f);
                    // 【终极防镂空修改】：把地面做得极厚（20米），向地底深处延伸
                    modelFloor = glm::translate(modelFloor, glm::vec3(worldX, h - 10.0f, worldZ));
                    modelFloor = glm::scale(modelFloor, glm::vec3(GRID_SIZE, 20.0f, GRID_SIZE));
                    glUniformMatrix4fv(glGetUniformLocation(shaderProgram, "model"), 1, GL_FALSE, glm::value_ptr(modelFloor));
                    glDrawArrays(GL_TRIANGLES, 0, 36);

                    // 天花板
                    glm::mat4 modelCeil = glm::mat4(1.0f);
                    // 【终极防镂空修改】：把天花板也做得极厚，向高空延伸
                    modelCeil = glm::translate(modelCeil, glm::vec3(worldX, h + 13.0f, worldZ));
                    modelCeil = glm::scale(modelCeil, glm::vec3(GRID_SIZE, 20.0f, GRID_SIZE));
                    glUniformMatrix4fv(glGetUniformLocation(shaderProgram, "model"), 1, GL_FALSE, glm::value_ptr(modelCeil));
                    glDrawArrays(GL_TRIANGLES, 0, 36);
                }
            }
        }

        // 小地图
        glDisable(GL_DEPTH_TEST);
        glViewport(1280 - 210, 720 - 210, 200, 200);
        glm::mat4 orthoProj = glm::ortho(-WORLD_HALF, WORLD_HALF, -WORLD_HALF, WORLD_HALF, 0.1f, 100.0f);
        glUniformMatrix4fv(glGetUniformLocation(shaderProgram, "projection"), 1, GL_FALSE, glm::value_ptr(orthoProj));
        glm::mat4 orthoView = glm::lookAt(glm::vec3(0.0f, 50.0f, 0.0f), glm::vec3(0.0f, 0.0f, 0.0f), glm::vec3(0.0f, 0.0f, -1.0f));
        glUniformMatrix4fv(glGetUniformLocation(shaderProgram, "view"), 1, GL_FALSE, glm::value_ptr(orthoView));

        glUniform3f(glGetUniformLocation(shaderProgram, "lightPos[0]"), 0.0f, 50.0f, 0.0f);
        glUniform3f(glGetUniformLocation(shaderProgram, "lightColor[0]"), 0.8f, 0.8f, 0.8f);
        glUniform3f(glGetUniformLocation(shaderProgram, "lightPos[1]"), 0.0f, 50.0f, 0.0f);
        glUniform3f(glGetUniformLocation(shaderProgram, "lightColor[1]"), 0.8f, 0.8f, 0.8f);

        for (int i = 0; i < MAP_SIZE; i++) {
            for (int j = 0; j < MAP_SIZE; j++) {
                if (map[i][j] == 1) {
                    float worldX = i * GRID_SIZE - WORLD_HALF + GRID_SIZE / 2.0f;
                    float worldZ = j * GRID_SIZE - WORLD_HALF + GRID_SIZE / 2.0f;
                    glm::mat4 model = glm::mat4(1.0f);
                    model = glm::translate(model, glm::vec3(worldX, 0.0f, worldZ));
                    model = glm::scale(model, glm::vec3(GRID_SIZE * 0.9f, 0.1f, GRID_SIZE * 0.9f));
                    glUniformMatrix4fv(glGetUniformLocation(shaderProgram, "model"), 1, GL_FALSE, glm::value_ptr(model));
                    glDrawArrays(GL_TRIANGLES, 0, 36);
                }
            }
        }

        glm::mat4 modelPlayer = glm::mat4(1.0f);
        modelPlayer = glm::translate(modelPlayer, glm::vec3(cameraPos.x, 0.5f, cameraPos.z));
        modelPlayer = glm::scale(modelPlayer, glm::vec3(0.6f, 0.6f, 0.6f));
        glUniformMatrix4fv(glGetUniformLocation(shaderProgram, "model"), 1, GL_FALSE, glm::value_ptr(modelPlayer));
        glDrawArrays(GL_TRIANGLES, 0, 36);

        glViewport(0, 0, 1280, 720);
        glEnable(GL_DEPTH_TEST);

        static double lastTime = glfwGetTime();
        static int frames = 0;
        frames++;
        if (glfwGetTime() - lastTime >= 1.0) {
            std::string title = "Backrooms | FPS: " + std::to_string(frames) + " | Pos: ("
                + std::to_string((int)cameraPos.x) + ", " + std::to_string((int)cameraPos.y) + ", " + std::to_string((int)cameraPos.z) + ")";
            glfwSetWindowTitle(window, title.c_str());
            frames = 0; lastTime += 1.0;
        }

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    glfwTerminate();
    return 0;
}