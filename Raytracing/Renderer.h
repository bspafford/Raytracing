#pragma once

#include <glad/glad.h>
#include <chrono>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libswscale/swscale.h>
#include <libavutil/imgutils.h>
}

#include "Texture.h"

class Camera;
class Shader;
class Text;

class Renderer {
public:
	static void StartRender(int width, int height, int spp, int bounces);
	static void NextFrame(Texture tex, GLuint width, GLuint height, Camera* camera);
	static void DrawText(Shader* textShader);
	static bool isRendering() { return rendering; };

	static void ToggleRecording();
	static void Update(float deltaTime, Camera* camera, Shader* textShader);
	static void playRecording();
	static bool isRecording() { return recording; };

private:
	static void UpdateCamera(Camera* camera);
	static void Finished();

	static void OpenRecordingFile(bool emptyFile = false);
	static void UpdateCameraFromRecording(Camera* camera);

	static inline bool rendering = false;
	static inline bool recording = false;
	static inline bool playingRecording = false;
	static inline int fps = 60;
	static inline int totalFrames = 120;
	static inline int currentFrame;

	// rendering stats
	static inline std::chrono::steady_clock::time_point renderStartTime;
	static inline std::chrono::steady_clock::time_point frameStartTime;

	static inline Text* infoText;

	static inline AVCodecContext* codecContext;
	static inline AVFormatContext* formatContext;
	static inline AVStream* videoStream = nullptr;
	static inline SwsContext* swsCtx = nullptr;
	static inline AVFrame* yuvFrame;
	static inline AVFrame* rgbFrame;
	static inline AVPacket* pkt;

	static inline std::fstream recordingFile;
	static inline std::string recordingString;
	static inline int recordingFrames = 0;
	static inline float updateTime = 0;
	static inline float recordingTime = 0;

	static inline std::string infoString;
};