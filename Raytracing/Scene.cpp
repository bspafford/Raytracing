#include "Scene.h"
#include "light.h"
#include "model.h"
#include "SSBO.h"
#include "Box.h"

#include "debugger.h"

void Scene::UnloadScene() {
	Model::DeleteAll();
	Light::DeleteAll();
	Box::DeleteAll();
}

void Scene::LoadScene(ComputeShader* computeShader, int sceneIndex) {
	if (currSceneIndex == sceneIndex)
		return;

	UnloadScene();

	switch(sceneIndex) {
	case 1:
		Light(glm::vec3(2, 5, 0), glm::vec3(0), LightType::Point, 50.f);
		Light(glm::vec3(-2, 5, 0), glm::vec3(0), LightType::Point, 50.f);
		new Model("models/sphere/sphere.gltf");
		new Model("models/cube/cube.gltf");
		new Model("models/sphere1/sphere.gltf");
		new Model("models/glassSphere/sphere.gltf");
		new Model("models/walls/walls.gltf");
		new Model("models/roughSphere/roughSphere.gltf");
		break;
	case 2:
		//Light(glm::vec3(0, 6.75254, 0), glm::vec3(0), LightType::Point, 30.f);
		//Light(glm::vec3(0, 6.75254, 0), glm::vec3(0, -1, -1), LightType::Sun, 100.f);
		//new Model("models/scene2/scene2.gltf");
		//new Model("models/baseColorScene/scene.gltf");
		//new Model("models/baseColorScene/elephant.gltf");
		//new Model("models/baseColorScene/monkey.gltf");
		new Model("models/dice/scene.gltf");
		//new Model("models/colorReflectTest/scene.gltf");
		//new Model("models/baseColorScene/monkeyReflect.gltf");
		//new Model("models/baseColorScene/noback.gltf");
		//new Model("models/reflect/scene.gltf");
		//new Model("models/PhlegmaticDragon/scene.gltf");
		//new Model("models/cube/cube.gltf");
		break;
	case 3:
		Light(glm::vec3(0, 3.55, 4.57929), glm::vec3(0), LightType::Point, 10.f);
		//new Model("models/box/box.gltf");
		new Model("models/roughness/scene.gltf");
		break;
	case 4:
		Light(glm::vec3(0, 6.75254, 0), glm::vec3(1, -1, 1), LightType::Sun, 100.f);
		new Model("models/scene4/scene4.gltf");
		break;
	case 5:
		Light(glm::vec3(0, 6.75254, 0), glm::vec3(1, -1, 1), LightType::Sun, 100.f);
		new Model("models/burger/burger.gltf");
		break;
	case 6:
		Light(glm::vec3(0, 6.75254, 0), glm::vec3(1, -1, 1), LightType::Sun, 100.f);
		new Model("models/Dragon/Dragon.gltf");
		break;
	case 7:
		Light(glm::vec3(0), glm::vec3(0, -1, -1), LightType::Sun, 10.f);
		new Model("models/RayTracing/RayTracing.gltf");
		break;
	case 8:
		Light(glm::vec3(0, 8, 0), glm::vec3(0), LightType::Point, 10.f);
		new Model("models/scene8/scene8.gltf");
		break;
	case 9:
		Light(glm::vec3(0), glm::vec3(1, -1, 1), LightType::Sun, 0.f);
		new Model("models/glassWithWater/glassWithWater.gltf");
		break;
	case 0:
		Light(glm::vec3(0), glm::vec3(.1, -1, .25), LightType::Sun, 0.f);
		new Model("models/sponza-palace/scene.gltf");
		break;
	}

	currSceneIndex = sceneIndex;

	LoadGPUData(computeShader);
}

bool intersectAABB(const glm::vec3 rayOrigin, const glm::vec3 rayDir, const glm::vec3 aabbMin, const glm::vec3 aabbMax) {
	glm::vec3 invDir = 1.0f / rayDir;

	glm::vec3 t0 = (aabbMin - rayOrigin) * invDir;
	glm::vec3 t1 = (aabbMax - rayOrigin) * invDir;

	glm::vec3 tmin = min(t0, t1);
	glm::vec3 tmax = max(t0, t1);

	float tEnter = glm::max(glm::max(tmin.x, tmin.y), tmin.z);
	float tExit = glm::min(glm::min(tmax.x, tmax.y), tmax.z);

	return tExit >= tEnter && tExit >= 0.0f;
}

void Scene::LoadGPUData(ComputeShader* computeShader) {
	std::cout << "starting GPU data load\n";
	auto startTime = std::chrono::steady_clock::now();

	computeShader->Activate();

	std::vector<GPUBoundingBox>	BVHList = Model::BVH();

	// assign Lights to SSBO
	bool hasSun;
	std::vector<GPULight> lights = Light::ToGPU(hasSun);
	SSBO::Bind(lights.data(), lights.size() * sizeof(GPULight), 5);
	computeShader->setInt("numLights", lights.size());
	computeShader->setInt("hasSun", hasSun);

	/*
	glm::vec3 startLoc(0.158f, 4.484f, 6.297f);
	glm::vec3 endLoc(4.48f, 0.15f, -5.83f);
	glm::vec3 dir = glm::normalize(endLoc - startLoc);

	// build box list for visual
	for (int i = 0; i < BVHList.size(); i++) {
		GPUBoundingBox& boundingBox = BVHList[i];
		if (intersectAABB(startLoc, dir, boundingBox.minLoc, boundingBox.maxLoc)) {
			Box* box = new Box(boundingBox.minLoc, boundingBox.maxLoc);
			if (boundingBox.isLeaf) // second half of list, meaning its last node
				box->setColor(glm::vec3(0, 1, 1));
		}
	}
	*/

	std::ofstream file("./models/bvhData.txt");
	if (file.is_open()) {
		for (int i = 0; i < BVHList.size(); i++) {
			glm::vec3 minLoc = BVHList[i].minLoc;
			glm::vec3 maxLoc = BVHList[i].maxLoc;
			glm::vec4 children = BVHList[i].children;
			GLuint isLeaf = BVHList[i].isLeaf;
			file << "(" << minLoc.x << "," << minLoc.y << "," << minLoc.z << "), (" << maxLoc.x << "," << maxLoc.y << "," << maxLoc.z << "), (" << children.x << "," << children.y << "," << children.z << "," << children.w << "), " << isLeaf << "\n";
		}
	}

	std::cout << "finished loading: " << std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - startTime).count() / 1000.f << "\n";
}