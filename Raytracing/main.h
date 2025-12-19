#pragma once
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <OpenImageDenoise/oidn.hpp>

class Camera;
class Light;
class Model;
class Shader;
class ComputeShader;
class Box;
class Texture;

class Main {
public:
	~Main();

	int createWindow();

	static glm::vec2 getScreenSize() { return screenSize; }

	static void increaseSampleCount();
	static void decreaseSampleCount();

	static inline bool rayTraceEnabled = true;
	static inline bool denoiseEnabled = false;

	static void ClearOutput();

private:
	void Start();
	void Update(float deltaTime);
	void DrawBoxes(Shader* shader);
	void DrawModels(Shader* shader);
	void setShaderUniforms(Shader* shader);

	static void FramebufferSizeCallback(GLFWwindow* window, int width, int height);
	static void KeyCallback(GLFWwindow* window, int key, int scancode, int action, int mods);
	
	GLFWwindow* window;
	static inline glm::vec2 screenSize = glm::vec2(800, 600);

	static inline Texture* quadTexture;

	unsigned int albedoTexture;
	unsigned int normalTexture;
	unsigned int depthTexture;
	unsigned int blurredTexture;

	Camera* camera;

	Shader* shader;
	Shader* quadShader;
	Shader* textShader;
	static inline ComputeShader* computeShader;
	ComputeShader* denoisingShader;

	GLuint quadVAO = 0;
	GLuint quadVBO;
	void setupQuad();
	void renderQuad();

	static inline int samplesPerPixel = 1;
	static inline int maxBounces = 5;
	static inline int desiredSamples = 10;

	// oidn
	oidn::FilterRef filter;
	oidn::DeviceRef device;
	oidn::BufferRef colorBuf;
	oidn::BufferRef albedoBuf;
	oidn::BufferRef normalBuf;
	std::vector<float> rgbaTOrgb(std::vector<float>& rgba);

	static inline bool drawBoundingBoxes = false;

	static inline int framesRendered = 0;
};