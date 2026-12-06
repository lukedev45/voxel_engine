#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include "Window.h"
#include "Shader.h"
#include "Camera.h"
#include "World.h"
#include "TextureLoader.h"
#include "Assets.h"
#include <algorithm>

// Start above the highest terrain so the camera never spawns inside a hill
Camera camera(glm::vec3(0.0f, 40.0f, 0.0f));
float lastX = 960.0f, lastY = 540.0f;
bool firstMouse = true;
bool leftMousePressed = false;
bool rightMousePressed = false;

// Block selection: 1=stone, 2=dirt, 3=grass
constexpr uint8_t BLOCK_TYPES[] = {1, 2, 3};
constexpr int NUM_BLOCK_TYPES = 3;
int selectedSlot = 2; // default to grass

void scrollCallback(GLFWwindow*, double, double yoffset) {
    selectedSlot -= (int)yoffset;
    selectedSlot = ((selectedSlot % NUM_BLOCK_TYPES) + NUM_BLOCK_TYPES) % NUM_BLOCK_TYPES;
}

void mouseCallback(GLFWwindow*, double xpos, double ypos) {
    if (firstMouse) {
        lastX = xpos;
        lastY = ypos;
        firstMouse = false;
    }
    float xOffset =  (xpos - lastX);
    float yOffset = -(ypos - lastY);
    lastX = xpos;
    lastY = ypos;
    camera.processMouse(xOffset, yOffset);
}

int main() {
    Window window(1920, 1080, "Voxel Engine");

    glfwSetInputMode(window.handle, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
    glfwSetCursorPosCallback(window.handle, mouseCallback);
    glfwSetScrollCallback(window.handle, scrollCallback);

    World world;

    Shader shader(assetPath("shaders/cube.vert"), assetPath("shaders/cube.frag"));

    unsigned int atlasTexture = TextureLoader::loadTexture(assetPath("textures/atlas.png"));
    shader.use();
    shader.setInt("texAtlas", 0);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, atlasTexture);

    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);

    // Sky setup — fullscreen quad rendered at the far plane
    Shader skyShader(assetPath("shaders/sky.vert"), assetPath("shaders/sky.frag"));
    // Horizon colour from sky.frag, shown if the sky ever fails to draw
    glClearColor(0.65f, 0.80f, 0.95f, 1.0f);
    float skyQuad[] = {
        -1.0f, -1.0f,
         1.0f, -1.0f,
         1.0f,  1.0f,
         1.0f,  1.0f,
        -1.0f,  1.0f,
        -1.0f, -1.0f,
    };
    unsigned int skyVAO, skyVBO;
    glGenVertexArrays(1, &skyVAO);
    glGenBuffers(1, &skyVBO);
    glBindVertexArray(skyVAO);
    glBindBuffer(GL_ARRAY_BUFFER, skyVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(skyQuad), skyQuad, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glBindVertexArray(0);

    // Block highlight — wireframe cube drawn on the targeted block
    Shader highlightShader(assetPath("shaders/highlight.vert"), assetPath("shaders/highlight.frag"));
    // 12 edges of a unit cube, slightly expanded to avoid z-fighting
    float e = 0.002f; // expansion offset
    float highlightVerts[] = {
        // Bottom face edges
        -e,-e,-e,  1+e,-e,-e,
        1+e,-e,-e, 1+e,-e,1+e,
        1+e,-e,1+e, -e,-e,1+e,
        -e,-e,1+e, -e,-e,-e,
        // Top face edges
        -e,1+e,-e,  1+e,1+e,-e,
        1+e,1+e,-e, 1+e,1+e,1+e,
        1+e,1+e,1+e, -e,1+e,1+e,
        -e,1+e,1+e, -e,1+e,-e,
        // Vertical edges
        -e,-e,-e, -e,1+e,-e,
        1+e,-e,-e, 1+e,1+e,-e,
        1+e,-e,1+e, 1+e,1+e,1+e,
        -e,-e,1+e, -e,1+e,1+e,
    };
    unsigned int highlightVAO, highlightVBO;
    glGenVertexArrays(1, &highlightVAO);
    glGenBuffers(1, &highlightVBO);
    glBindVertexArray(highlightVAO);
    glBindBuffer(GL_ARRAY_BUFFER, highlightVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(highlightVerts), highlightVerts, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glBindVertexArray(0);

    // HUD shader (crosshair + hotbar)
    Shader hudShader(assetPath("shaders/crosshair.vert"), assetPath("shaders/crosshair.frag"));

    // Crosshair — two small lines in NDC space
    float crosshairSize = 0.02f;
    float crosshairVerts[] = {
        -crosshairSize, 0.0f,
         crosshairSize, 0.0f,
         0.0f, -crosshairSize,
         0.0f,  crosshairSize,
    };
    unsigned int crosshairVAO, crosshairVBO;
    glGenVertexArrays(1, &crosshairVAO);
    glGenBuffers(1, &crosshairVBO);
    glBindVertexArray(crosshairVAO);
    glBindBuffer(GL_ARRAY_BUFFER, crosshairVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(crosshairVerts), crosshairVerts, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glBindVertexArray(0);

    // Hotbar — 3 slots at the bottom center of screen
    float slotSize = 0.04f;
    float slotGap  = 0.01f;
    float hotbarY  = -0.90f;
    // Build slot quads (2 triangles each) + outline for selected slot
    // We'll update the VBO each frame for the selection highlight
    unsigned int hotbarVAO, hotbarVBO;
    glGenVertexArrays(1, &hotbarVAO);
    glGenBuffers(1, &hotbarVBO);
    glBindVertexArray(hotbarVAO);
    glBindBuffer(GL_ARRAY_BUFFER, hotbarVBO);
    glBufferData(GL_ARRAY_BUFFER, 16 * sizeof(float), nullptr, GL_DYNAMIC_DRAW);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glBindVertexArray(0);

    // Start the clock now, so loading time above doesn't count as the first frame's movement
    double lastFrame = glfwGetTime();

    while (!window.shouldClose()) {
        // Nothing to draw into while minimised, and the aspect ratio would be undefined
        if (window.isMinimized()) {
            glfwWaitEvents();
            lastFrame = glfwGetTime();
            continue;
        }

        double currentFrame = glfwGetTime();
        // Clamp so a long stall (window drag, breakpoint) can't teleport the camera
        float deltaTime = (float)std::min(currentFrame - lastFrame, 0.1);
        lastFrame = currentFrame;

        if (window.isKeyPressed(GLFW_KEY_ESCAPE))
            glfwSetWindowShouldClose(window.handle, true);

        camera.processKeyboard(
            window.isKeyPressed(GLFW_KEY_W),
            window.isKeyPressed(GLFW_KEY_S),
            window.isKeyPressed(GLFW_KEY_A),
            window.isKeyPressed(GLFW_KEY_D),
            deltaTime
        );

        // Block selection via number keys
        if (window.isKeyPressed(GLFW_KEY_1)) selectedSlot = 0;
        if (window.isKeyPressed(GLFW_KEY_2)) selectedSlot = 1;
        if (window.isKeyPressed(GLFW_KEY_3)) selectedSlot = 2;

        // Block breaking (left click) and placing (right click)
        bool leftDown = glfwGetMouseButton(window.handle, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS;
        bool rightDown = glfwGetMouseButton(window.handle, GLFW_MOUSE_BUTTON_RIGHT) == GLFW_PRESS;

        // One raycast per frame, shared by break, place and the highlight
        RaycastHit hit = world.raycast(camera.position, camera.getForward());
        bool edited = false;

        if (leftDown && !leftMousePressed && hit.hit) {
            world.setVoxel(hit.blockPos.x, hit.blockPos.y, hit.blockPos.z, 0);
            edited = true;
        }
        // A zero normal means the camera is inside the block, so there's no face to place against
        if (rightDown && !rightMousePressed && hit.hit && hit.normal != glm::ivec3(0)) {
            glm::ivec3 placePos = hit.blockPos + hit.normal;
            // Don't place a block where the player is standing
            glm::ivec3 playerBlock((int)floor(camera.position.x), (int)floor(camera.position.y), (int)floor(camera.position.z));
            glm::ivec3 playerHead = playerBlock + glm::ivec3(0, 1, 0);
            if (placePos != playerBlock && placePos != playerHead) {
                world.setVoxel(placePos.x, placePos.y, placePos.z, BLOCK_TYPES[selectedSlot]);
                edited = true;
            }
        }
        if (edited)
            hit = world.raycast(camera.position, camera.getForward());
        leftMousePressed = leftDown;
        rightMousePressed = rightDown;

        world.update(camera.position);

        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glm::mat4 view = camera.getViewMatrix();
        glm::mat4 projection = glm::perspective(
            glm::radians(70.0f),
            window.getAspectRatio(),
            0.1f,
            500.0f
        );

        // Draw sky first, with depth testing off: sky.vert puts it exactly on the far
        // plane (depth 1.0), which the default GL_LESS test against the cleared depth
        // buffer (also 1.0) would reject. Nothing needs depth here since it's drawn first.
        glDisable(GL_DEPTH_TEST);
        skyShader.use();
        glm::mat4 invViewProj = glm::inverse(projection * view);
        skyShader.setMat4("invViewProj", invViewProj);
        skyShader.setVec3("cameraPos", camera.position);
        glBindVertexArray(skyVAO);
        glDrawArrays(GL_TRIANGLES, 0, 6);
        glBindVertexArray(0);
        glEnable(GL_DEPTH_TEST);

        // Draw world
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, atlasTexture);
        shader.use();
        world.render(shader, view, projection);

        // Draw block highlight wireframe
        if (hit.hit) {
            glDisable(GL_CULL_FACE);
            highlightShader.use();
            glm::mat4 highlightModel = glm::translate(glm::mat4(1.0f),
                glm::vec3(hit.blockPos));
            highlightShader.setMat4("model", highlightModel);
            highlightShader.setMat4("view", view);
            highlightShader.setMat4("projection", projection);
            highlightShader.setVec3("color", glm::vec3(0.1f, 0.1f, 0.1f));
            glLineWidth(2.0f);
            glBindVertexArray(highlightVAO);
            glDrawArrays(GL_LINES, 0, 24);
            glBindVertexArray(0);
            glEnable(GL_CULL_FACE);
        }

        // Draw HUD on top of everything
        glDisable(GL_DEPTH_TEST);
        hudShader.use();

        // Crosshair
        hudShader.setVec3("color", glm::vec3(1.0f));
        glBindVertexArray(crosshairVAO);
        glDrawArrays(GL_LINES, 0, 4);

        // Hotbar slots
        // Block colors: stone=gray, dirt=brown, grass=green
        static const glm::vec3 blockColors[] = {
            {0.5f, 0.5f, 0.5f},  // stone
            {0.45f, 0.3f, 0.15f}, // dirt
            {0.3f, 0.65f, 0.2f},  // grass
        };

        float totalWidth = NUM_BLOCK_TYPES * slotSize * 2 + (NUM_BLOCK_TYPES - 1) * slotGap;
        float startX = -totalWidth / 2.0f;

        glBindVertexArray(hotbarVAO);
        glBindBuffer(GL_ARRAY_BUFFER, hotbarVBO);

        for (int i = 0; i < NUM_BLOCK_TYPES; i++) {
            float x = startX + i * (slotSize * 2 + slotGap);
            float y = hotbarY;

            // Draw filled quad for each slot
            float quad[] = {
                x, y,
                x + slotSize * 2, y,
                x + slotSize * 2, y + slotSize * 2,
                x + slotSize * 2, y + slotSize * 2,
                x, y + slotSize * 2,
                x, y,
            };
            glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(quad), quad);
            hudShader.setVec3("color", blockColors[i] * (i == selectedSlot ? 1.0f : 0.5f));
            glDrawArrays(GL_TRIANGLES, 0, 6);

            // Draw selection outline
            if (i == selectedSlot) {
                float outline[] = {
                    x, y,  x + slotSize * 2, y,
                    x + slotSize * 2, y,  x + slotSize * 2, y + slotSize * 2,
                    x + slotSize * 2, y + slotSize * 2,  x, y + slotSize * 2,
                    x, y + slotSize * 2,  x, y,
                };
                glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(outline), outline);
                hudShader.setVec3("color", glm::vec3(1.0f));
                glDrawArrays(GL_LINES, 0, 8);
            }
        }

        glBindVertexArray(0);
        glEnable(GL_DEPTH_TEST);

        window.swapAndPoll();
    }

    return 0;
}
