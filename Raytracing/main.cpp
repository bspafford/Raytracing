#include "main.h"
#include "Camera.h"
#include "model.h"
#include "computeShader.h"
#include "Box.h"
#include "Scene.h"
#include "Renderer.h"
#include "Text.h"

#include "debugger.h"

int main() {
	_CrtSetDbgFlag(_CRTDBG_ALLOC_MEM_DF | _CRTDBG_LEAK_CHECK_DF);

	Main* _main = new Main();
	int error = _main->createWindow();
	delete _main;
	return error;
}

void Main::setupQuad() {
	float quadVertices[] = {
		// positions        // texcoords
		 1.0f,  1.0f, 0.0f,  1.0f, 1.0f,   // top right
		-1.0f, -1.0f, 0.0f,  0.0f, 0.0f,   // bottom left
		 1.0f, -1.0f, 0.0f,  1.0f, 0.0f,   // bottom right

		-1.0f, -1.0f, 0.0f,  0.0f, 0.0f,   // bottom left
		 1.0f,  1.0f, 0.0f,  1.0f, 1.0f,    // top right
		-1.0f,  1.0f, 0.0f,  0.0f, 1.0f   // top left
	};

	glGenVertexArrays(1, &quadVAO);
	glGenBuffers(1, &quadVBO);
	glBindVertexArray(quadVAO);
	glBindBuffer(GL_ARRAY_BUFFER, quadVBO);
	glBufferData(GL_ARRAY_BUFFER, sizeof(quadVertices), quadVertices, GL_STATIC_DRAW);
	glEnableVertexAttribArray(0);
	glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)0);
	glEnableVertexAttribArray(1);
	glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)(3 * sizeof(float)));
	glBindVertexArray(0);
}

void Main::renderQuad() {
	quadShader->Activate();
	glBindVertexArray(quadVAO);
	glDrawArrays(GL_TRIANGLES, 0, 6);
	glBindVertexArray(0);
}

int Main::createWindow() {
	screenSize = glm::vec2(1920, 1080);

	glfwInit();

	glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
	glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 4);
	glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

	window = glfwCreateWindow(screenSize.x, screenSize.y, "Raytracing", nullptr, nullptr);

	if (window == nullptr) {
		std::cout << "Failed to create GLFW window\n";
		glfwTerminate();
		return -1;
	}

	glfwSetWindowPos(window, 0, 0);
	glfwMakeContextCurrent(window);
	glfwSetFramebufferSizeCallback(window, Main::FramebufferSizeCallback);
	glfwSetKeyCallback(window, Main::KeyCallback);

	if (!gladLoadGL()) {
		return -1;
	}

	glViewport(0, 0, screenSize.x, screenSize.y);

	glEnable(GL_CULL_FACE);
	glCullFace(GL_BACK);
	glFrontFace(GL_CCW);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

	Start();

	// setup textures for Compute shader
	quadTexture = new Texture(0, screenSize);
	Texture albedoTexture(1, screenSize);
	Texture normalTexture(2, screenSize);
	Texture depthTexture(3, screenSize);
	Texture blurredTexture(4, screenSize);

	setupQuad();

	glm::vec2 prevMousePos(0, 0);
	Text* fpsText = new Text();
	auto lastTime = std::chrono::steady_clock::now();
	float time = 0;
	while (!glfwWindowShouldClose(window)) {
		auto currentTime = std::chrono::steady_clock::now();
		float deltaTime = std::chrono::duration<float>(currentTime - lastTime).count();
		lastTime = currentTime;
		time += deltaTime;
		//std::cout << "fps: " << 1.f / deltaTime << "\n";

		glfwPollEvents();

		Update(deltaTime);

		if (rayTraceEnabled) { // render raytraced
			glDisable(GL_DEPTH_TEST);
			computeShader->Activate();

			glm::dvec2 mousePos;
			glfwGetCursorPos(window, &mousePos.x, &mousePos.y);
			//if (prevMousePos.x != mousePos.x && prevMousePos.y != mousePos.y)
			//	ClearOutput();
			float depthOfField = mousePos.x / screenSize.x * 3.f;
			float focusDistance = mousePos.y / screenSize.y * 20.f;
			computeShader->setFloat("depthOfField", 0.f);
			//computeShader->setFloat("depthOfField", depthOfField);
			//computeShader->setFloat("focusDistance", 10.f);
			computeShader->setFloat("focusDistance", focusDistance);

			prevMousePos = mousePos;
			//std::cout << "depth: " << depthOfField << ", focus: " << focusDistance << "\n";
			
			computeShader->setMat4("projection", camera->cameraMatrix);
			computeShader->setMat4("invProj", glm::inverse(camera->cameraMatrix));
			computeShader->setVec3("camPos", camera->Position);

			glm::vec3 camForward = glm::normalize(camera->Orientation);
			glm::vec3 camRight = glm::normalize(glm::cross(camForward, glm::vec3(0.f, 1.f, 0.f)));
			glm::vec3 camUp = glm::cross(camRight, camForward);
			computeShader->setVec3("camForward", camForward);
			computeShader->setVec3("camRight", camRight);
			computeShader->setVec3("camUp", camUp);
			
			computeShader->setMat4("view", camera->view);
			computeShader->setMat4("invView", glm::inverse(camera->view));
			computeShader->setFloat("aspect", screenSize.x / screenSize.y);
			computeShader->setFloat("fov", camera->FOVdeg);
			computeShader->setFloat("time", time);
			
			int sizeX = 8;
			int sizeY = 4;
			const int tileSize = 64;
			framesRendered += samplesPerPixel;
			computeShader->setInt("framesRendered", framesRendered);

			for (int ty = 0; ty < screenSize.y; ty += tileSize)
				for (int tx = 0; tx < screenSize.x; tx += tileSize) {
					computeShader->setVec2("offset", { tx, ty });

					int tileWidth = tileSize < screenSize.x - tx ? tileSize : screenSize.x - tx;
					int tileHeight = tileSize < screenSize.y - ty ? tileSize : screenSize.y - ty;
					int groupsX = (tileWidth + sizeX - 1) / sizeX;
					int groupsY = (tileHeight + sizeY - 1) / sizeY;

					glDispatchCompute(groupsX, groupsY, 1);
				}
			// make sure writing to image has finished before read
			glMemoryBarrier(GL_SHADER_IMAGE_ACCESS_BARRIER_BIT);

			// denoising
			bool useBlur = false;
			if (useBlur) {
				denoisingShader->Activate();
				glDispatchCompute(glm::ceil(screenSize.x / 8), glm::ceil(screenSize.y / 8), 1);
				glMemoryBarrier(GL_SHADER_IMAGE_ACCESS_BARRIER_BIT);
			}

			// only denoise if rendering
			if (false) { // denoiseEnabled || Renderer::isRendering()
				// Fill the input image buffers
				// color
				int rgbaSize = screenSize.x * screenSize.y * 4;
				int rgbSize = screenSize.x * screenSize.y * 3 * sizeof(float);
				float* colorPtr = (float*)colorBuf.getData();
				std::vector<float> rgbaCPU(rgbaSize);
				quadTexture->Bind();
				glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_FLOAT, rgbaCPU.data());
				memcpy(colorPtr, rgbaTOrgb(rgbaCPU).data(), rgbSize);

				// albedo
				float* albedoPtr = (float*)albedoBuf.getData();
				albedoTexture.Bind();
				glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_FLOAT, rgbaCPU.data());
				memcpy(albedoPtr, rgbaTOrgb(rgbaCPU).data(), rgbSize);

				// normal
				float* normalPtr = (float*)normalBuf.getData();
				normalTexture.Bind();
				glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_FLOAT, rgbaCPU.data());
				memcpy(normalPtr, rgbaTOrgb(rgbaCPU).data(), rgbSize);

				// Filter the beauty image
				filter.execute();

				// upload back to glTexture
				quadTexture->Bind();
				std::vector<float> rgba(rgbaSize);
				for (int i = 0; i < screenSize.x * screenSize.y; i++) {
					rgba[i * 4 + 0] = colorPtr[i * 3 + 0];
					rgba[i * 4 + 1] = colorPtr[i * 3 + 1];
					rgba[i * 4 + 2] = colorPtr[i * 3 + 2];
					rgba[i * 4 + 3] = 1.f;
				}
				glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, screenSize.x, screenSize.y, GL_RGBA, GL_FLOAT, rgba.data());

				// Check for errors
				const char* errorMessage;
				if (device.getError(errorMessage) != oidn::Error::None)
					std::cout << "Error: " << errorMessage << std::endl;
			}
			
			quadShader->Activate();
			quadShader->setInt("tex", 0);
			glActiveTexture(GL_TEXTURE0);

			if (useBlur)
				blurredTexture.Bind();
			else
				quadTexture->Bind();
			renderQuad();

			Renderer::DrawText(textShader);
			if (framesRendered >= desiredSamples) {
				Renderer::NextFrame(*quadTexture, screenSize.x, screenSize.y, camera);
			}

			//DrawBoxes(shader);
		} else { // render rasterized
			glEnable(GL_DEPTH_TEST);
			glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
			DrawModels(shader);
		}

		DrawBoxes(shader);
		Renderer::Update(deltaTime, camera, textShader);

		if (!Renderer::isRendering() && !Renderer::isRecording()) {
			std::stringstream stream;
			stream << std::fixed << std::setprecision(2) << 1.f / deltaTime;
			std::string fps = stream.str();
			//fpsText->draw(textShader, "FPS: " + fps);
			fpsText->draw(textShader, "Samples: " + std::to_string(framesRendered));
		}

		GLenum error;
		while ((error = glGetError()) != GL_NO_ERROR)
			std::cout << "OpenGL Error: " << error << std::endl;

		glfwSwapBuffers(window);
	}

	glfwDestroyWindow(window);
	glfwTerminate();
	return 0;
}

Main::~Main() {
	delete shader;
	delete quadShader;
	delete textShader;
	delete computeShader;
	delete denoisingShader;
	delete camera;

	Scene::UnloadScene();
}

void Main::Start() {
	rayTraceEnabled = true;

	shader = new Shader("shader.vert", "shader.frag");
	quadShader = new Shader("quadShader.vert", "quadShader.frag");
	textShader = new Shader("textShader.vert", "textShader.frag");
	computeShader = new ComputeShader("temp.comp");
	denoisingShader = new ComputeShader("denoising.comp");

	//camera = new Camera(screenSize.x, screenSize.y, glm::vec3(18.f, 5.f, 0.f));
	//camera->Orientation = glm::normalize(glm::vec3(0, camera->Position.y, 0) - camera->Position);
	
	//glm::vec3 camPos(-9.99325f, 2.34267f, 2.63971f);
	//glm::vec3 camRot(0.95676f, -0.142532f, -0.253565f);
	glm::vec3 camPos(0, 3.5f, 14);
	//glm::vec3 camPos(0, 2.5f, 5.5f);
	//glm::vec3 camRot = glm::normalize(glm::vec3(0, 1, 0) - camPos);
	camera = new Camera(screenSize.x, screenSize.y, camPos);
	//camera->Orientation = camRot;

	Scene::LoadScene(computeShader, 3);

	denoiseEnabled = false;
	samplesPerPixel = 2;
	desiredSamples = 1;
	maxBounces = 30;
	computeShader->Activate();
	computeShader->setInt("samplesPerPixel", samplesPerPixel);
	computeShader->setInt("maxBounces", maxBounces);

	// OIDN Setup
	device = oidn::newDevice(oidn::DeviceType::CUDA);
	device.commit();

	colorBuf = device.newBuffer(screenSize.x * screenSize.y * 3 * sizeof(float));
	albedoBuf = device.newBuffer(screenSize.x * screenSize.y * 3 * sizeof(float));
	normalBuf = device.newBuffer(screenSize.x * screenSize.y * 3 * sizeof(float));

	filter = device.newFilter("RT"); // generic ray tracing filter
	filter.setImage("color", colorBuf, oidn::Format::Float3, screenSize.x, screenSize.y);	// beauty
	filter.setImage("albedo", albedoBuf, oidn::Format::Float3, screenSize.x, screenSize.y);	// auxiliary
	filter.setImage("normal", normalBuf, oidn::Format::Float3, screenSize.x, screenSize.y);	// auxiliary
	filter.setImage("output", colorBuf, oidn::Format::Float3, screenSize.x, screenSize.y);	// denoised beauty
	filter.set("hdr", true); // beauty image is HDR
	filter.commit();
}

void Main::Update(float deltaTime) {
	shader->Activate();

	camera->Update(deltaTime, window, shader, screenSize);

	std::cout << "cam pos: (" << camera->Position.x << ", " << camera->Position.y << ", " << camera->Position.z << "), cam rot: (" << camera->Orientation.x << ", " << camera->Orientation.y << ", " << camera->Orientation.z << ")\n";
}

void Main::setShaderUniforms(Shader* shader) {
	shader->Activate();
	camera->Matrix(shader, "camMatrix");
	shader->setMat4("model", glm::mat4(1));
	shader->setMat4("translation", glm::mat4(1));
	shader->setMat4("rotation", glm::mat4_cast(glm::quat(1, 0, 0, 0)));
	shader->setMat4("scale", glm::mat4(1));
	shader->setVec3("camPos", camera->Position);
}

void Main::DrawBoxes(Shader* shader) {
	if (!drawBoundingBoxes)
		return;

	setShaderUniforms(shader);
	shader->setInt("isTextureBound", false);
	shader->setVec3("baseColorFactor", glm::vec3(1, 0, 0));
	for (Box* box : Box::instances)
		box->draw(shader);
}

void Main::DrawModels(Shader* shader) {
	setShaderUniforms(shader);
	for (Model* model : Model::instances)
		model->Draw(shader, camera);
}

void Main::FramebufferSizeCallback(GLFWwindow* window, int width, int height) {
	if (Renderer::isRendering())
		return;

	screenSize = { float(width), float(height) };
	glfwSetWindowSize(window, screenSize.x, screenSize.y);


}

void Main::KeyCallback(GLFWwindow* window, int key, int scancode, int action, int mods) {
	if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS) {
		glfwSetWindowShouldClose(window, true);
	}

	if (key == GLFW_KEY_E && action == GLFW_PRESS) {
		Main::rayTraceEnabled = !Main::rayTraceEnabled;
	}

	if (key >= GLFW_KEY_0 && key <= GLFW_KEY_9 && action == GLFW_PRESS) {
		Scene::LoadScene(computeShader, key - GLFW_KEY_0);
	}

	if (key == GLFW_KEY_R && action == GLFW_PRESS) { // render
		rayTraceEnabled = true;
		Renderer::StartRender(screenSize.x, screenSize.y, desiredSamples, maxBounces);
	}

	if (key == GLFW_KEY_L && action == GLFW_PRESS) { // toggle recording
		Renderer::ToggleRecording();
	}

	if (key == GLFW_KEY_P && action == GLFW_PRESS) {
		Renderer::playRecording();
	}

	if (key == GLFW_KEY_N && action == GLFW_PRESS) {
		denoiseEnabled = !denoiseEnabled;
	}

	if (key == GLFW_KEY_EQUAL && action == GLFW_PRESS) { // increase spp
		increaseSampleCount();
	}

	if (key == GLFW_KEY_MINUS && action == GLFW_PRESS) { // decrease spp
		decreaseSampleCount();
	}

	if (key == GLFW_KEY_M && action == GLFW_PRESS) {
		drawBoundingBoxes = !drawBoundingBoxes;
		std::cout << "switched: " << drawBoundingBoxes << "\n";
	}
}

std::vector<float> Main::rgbaTOrgb(std::vector<float>& rgba) {
	std::vector<float> rgb(rgba.size() / 4 * 3);
	for (int i = 0; i < rgba.size() / 4; i++) {
		rgb[i*3+0] = rgba[i*4+0];
		rgb[i*3+1] = rgba[i*4+1];
		rgb[i*3+2] = rgba[i*4+2];
	}
	return rgb;
}

void Main::increaseSampleCount() {
	samplesPerPixel += 1;
	computeShader->Activate();
	computeShader->setInt("samplesPerPixel", samplesPerPixel);
	std::cout << "Samples per pixel: " << samplesPerPixel << "\n";
}

void Main::decreaseSampleCount() {
	if (samplesPerPixel > 1)
		samplesPerPixel -= 1;
	computeShader->Activate();
	computeShader->setInt("samplesPerPixel", samplesPerPixel);
	std::cout << "Samples per pixel: " << samplesPerPixel << "\n";
}

void Main::ClearOutput() {
	framesRendered = 0;
	float clearColor[4] = { 0, 0, 0, 1 };
	glClearTexImage(quadTexture->ID, 0, GL_RGBA, GL_FLOAT, &clearColor);
}