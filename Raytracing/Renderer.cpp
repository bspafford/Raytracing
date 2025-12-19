#include "Renderer.h"
#include "camera.h"
#include "Scene.h"
#include "shaderClass.h"
#include "Text.h"
#include "main.h"
#include "Scene.h"

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

#include <iostream>
#include <ostream>
#include <iomanip>
#include <algorithm>
#include <filesystem>

#include "debugger.h"

void Renderer::StartRender(int width, int height, int spp, int bounces) {
	// disable window resizing during rendering
	currentFrame = 0;
	rendering = true;
	renderStartTime = std::chrono::steady_clock::now();
	frameStartTime = std::chrono::steady_clock::now();

	if (!infoText)
		infoText = new Text();

	// setup ffmpeg
	std::string outputPath = "Renders/Scene-" + std::to_string(Scene::getCurrSceneIndex()) + "_spp-" + std::to_string(spp) + "_bounces-" + std::to_string(bounces) + ".mp4";
	if (!formatContext) {
		avformat_alloc_output_context2(&formatContext, nullptr, nullptr, outputPath.c_str());
		if (!formatContext)
			throw std::runtime_error("Could not allocate output format context");
	}
	const AVCodec* codec = avcodec_find_encoder(AV_CODEC_ID_H264);
	if (!codecContext) {
		if (!codec)
			throw std::runtime_error("H.264 encoder not found");

		codecContext = avcodec_alloc_context3(codec);
		if (!codecContext)
			throw std::runtime_error("Could not allocate codec context");

		codecContext->codec_id = codec->id;
		codecContext->bit_rate = 4000000;
		codecContext->width = width;
		codecContext->height = height;
		codecContext->time_base = AVRational{ 1, fps };
		codecContext->framerate = AVRational{ fps, 1 };
		codecContext->gop_size = 12;
		codecContext->max_b_frames = 3;
		codecContext->pix_fmt = AV_PIX_FMT_YUV420P;
	}
	if (!videoStream) {
		videoStream = avformat_new_stream(formatContext, nullptr);
		avcodec_parameters_from_context(videoStream->codecpar, codecContext);
		videoStream->time_base = codecContext->time_base;
	}

	avio_open(&formatContext->pb, outputPath.c_str(), AVIO_FLAG_WRITE);
	avcodec_open2(codecContext, codec, nullptr);
	avformat_write_header(formatContext, nullptr);

	swsCtx = sws_getContext(
		width, height, AV_PIX_FMT_RGBA,
		width, height, AV_PIX_FMT_YUV420P,
		SWS_BILINEAR, nullptr, nullptr, nullptr
	);

	if (!rgbFrame) {
		rgbFrame = av_frame_alloc();
		rgbFrame->format = AV_PIX_FMT_RGBA;
		rgbFrame->width = width;
		rgbFrame->height = height;
		av_frame_get_buffer(rgbFrame, 0);
	}

	if (!yuvFrame) {
		yuvFrame = av_frame_alloc();
		yuvFrame->format = AV_PIX_FMT_YUV420P;
		yuvFrame->width = width;
		yuvFrame->height = height;
		yuvFrame->pict_type = AV_PICTURE_TYPE_I;
		av_frame_get_buffer(yuvFrame, 32);
	}

	pkt = av_packet_alloc();

	OpenRecordingFile();
	if (recordingFile.is_open()) {
		std::string line;
		if (std::getline(recordingFile, line))
			totalFrames = std::stoi(line);
	} else {
		totalFrames = 120;
	}
}

void Renderer::NextFrame(Texture tex, GLuint width, GLuint height, Camera* camera) {
	if (!rendering)
		return;

	// read back texture from GPU
	tex.Bind();

	std::vector<float> floats(width * height * 4);
	stbi_flip_vertically_on_write(true);
	glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_FLOAT, floats.data());

	// convert GL_RGBA32F to 8 bit for png
	std::vector<unsigned char> bytes(width * height * 4);
	for (int i = 0; i < width * height * 4; i++) {
		float f = std::clamp(floats[i], 0.f, 1.f);
		bytes[i] = static_cast<unsigned char>(f * 255.f);
	}

	// PNGs
	/*
	// add padding to frame num
	std::ostringstream oss;
	oss << std::setw(4) << std::setfill('0') << currentFrame;
	std::string filePathName = "Renders/Scene_" + std::to_string(Scene::getCurrSceneIndex()) + "-" + oss.str() + ".png";
	// write to .png file
	stbi_write_png(filePathName.c_str(), width, height, 4, bytes.data(), width * 4);
	*/

	// mp4
	// copy OpenGL pixels to frame->data[0]
	for (int y = 0; y < height; y++) {
		int srcY = height - 1 - y;
		memcpy(
			rgbFrame->data[0] + y * rgbFrame->linesize[0],
			bytes.data() + srcY * width * 4,
			width * 4
		);
	}

	int64_t pts = (currentFrame) * videoStream->time_base.den / (videoStream->time_base.num * fps);
	rgbFrame->pts = pts;
	yuvFrame->pts = pts;

	// convert RGBA -> yuv420p
	sws_scale(
		swsCtx,
		rgbFrame->data, rgbFrame->linesize,
		0, height,
		yuvFrame->data, yuvFrame->linesize
	);
	// send it to the encoder
	if (avcodec_send_frame(codecContext, yuvFrame) < 0)
		std::runtime_error("Error sending frame to encoder");

	while (avcodec_receive_packet(codecContext, pkt) == 0) {
		pkt->stream_index = videoStream->index;
		av_interleaved_write_frame(formatContext, pkt);
		av_packet_unref(pkt);
	}

	UpdateCamera(camera);

	std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
	float frameTime = std::chrono::duration_cast<std::chrono::milliseconds>(now - frameStartTime).count() / 1000.f;
	float timeFromStart = std::chrono::duration_cast<std::chrono::milliseconds>(now - renderStartTime).count() / 1000.f;
	float estimatedRemainingTime = timeFromStart / (currentFrame+1) * (totalFrames) - timeFromStart;

	infoString = "Frame " + std::to_string(currentFrame) + " | Last: " + std::to_string(frameTime) + " | Time: " + std::to_string(timeFromStart) + " | Remaining : " + std::to_string(estimatedRemainingTime);

	frameStartTime = now;

	// increase frame num
	currentFrame++;
	if (currentFrame >= totalFrames) {
		std::cout << "Rendering complete! Took " << timeFromStart << " seconds\n";
		Finished();
	}

	Main::ClearOutput();
}

void Renderer::DrawText(Shader* textShader) {
	if (infoText)
		infoText->draw(textShader, infoString);
}

void Renderer::Finished() {
	rendering = false;

	Main::rayTraceEnabled = false; // disable raytracing when finished rendering

	avcodec_send_frame(codecContext, nullptr); // flush
	while (avcodec_receive_packet(codecContext, pkt) == 0) {
		pkt->stream_index = videoStream->index;
		av_interleaved_write_frame(formatContext, pkt);
		av_packet_unref(pkt);
	}

	av_write_trailer(formatContext);
	avio_close(formatContext->pb);
}

void Renderer::UpdateCamera(Camera* camera) {
	//Main::increaseSampleCount();

	//return;

	//if (std::filesystem::exists("SceneRecordings/Scene-" + std::to_string(Scene::getCurrSceneIndex()) + ".txt")) {
	//	UpdateCameraFromRecording(camera);
	//} else {
		// old simple circular path animation
		float PI = 3.14159265359;
		float x = currentFrame / 120.f - (PI / 6.f);
		glm::vec3 lookAt = glm::vec3(0.f, .5f, 0.f);
		camera->Position = glm::vec3(sin(x) * 15.f, 3.5f, cos(x) * 15.f);
		camera->Orientation = glm::normalize(lookAt - camera->Position);
	//}
}

void Renderer::ToggleRecording() {
	recording = !recording;
	recordingTime = 0.f;

	if (!infoText)
		infoText = new Text();

	updateTime = 0.f;

	if (recording) {
		OpenRecordingFile(true);
	} else {
		recordingString.insert(0, std::to_string(recordingFrames) + "\n");
		recordingFile << recordingString;
		recordingString = "";
		recordingFrames = 0;
		recordingFile.close();
	}
}

void Renderer::Update(float deltaTime, Camera* camera, Shader* textShader) {
	float spf = 1.f / fps;
	if (recording) {
		updateTime += deltaTime;
		recordingTime += deltaTime;

		std::string textString = "Recording: " + std::to_string(recordingTime);
		infoText->draw(textShader, textString);

		if (updateTime >= spf) { // records every 1 / fps seconds
			updateTime -= spf;
			std::string pos = std::to_string(camera->Position.x) + "," + std::to_string(camera->Position.y) + "," + std::to_string(camera->Position.z);
			std::string dir = std::to_string(camera->Orientation.x) + "," + std::to_string(camera->Orientation.y) + "," + std::to_string(camera->Orientation.z);
			recordingString += "(" + pos + "), (" + dir + ")\n";
			recordingFrames++;
		}
	}
	
	if (playingRecording) {
		updateTime += deltaTime;
		std::string textString = "Playing Recording";
		infoText->draw(textShader, textString);
		if (updateTime >= spf) { // plays back every 1 / fps seconds
			updateTime -= spf;
			UpdateCameraFromRecording(camera);
		}
	}
}

void Renderer::playRecording() {
	playingRecording = !playingRecording;

	if (!infoText)
		infoText = new Text();

	if (playingRecording)
		OpenRecordingFile();
	else
		recordingFile.close();
}

void Renderer::UpdateCameraFromRecording(Camera* camera) {
	std::string line;
	if (std::getline(recordingFile, line)) {
		// parse line
		size_t pos1 = line.find('(');
		size_t pos2 = line.find(')', pos1);
		std::string posStr = line.substr(pos1 + 1, pos2 - pos1 - 1);
		size_t posComma = posStr.find(',');
		glm::vec3 position = glm::vec3(
			std::stof(posStr.substr(0, posComma)),
			std::stof(posStr.substr(posComma + 1, posStr.find(',', posComma + 1) - posComma - 1)),
			std::stof(posStr.substr(posStr.find(',', posComma + 1) + 1))
		);
		size_t oriStart = line.find('(', pos2);
		size_t oriEnd = line.find(')', oriStart);
		std::string oriStr = line.substr(oriStart + 1, oriEnd - oriStart - 1);
		size_t oriComma = oriStr.find(',');
		glm::vec3 orientation = glm::vec3(
			std::stof(oriStr.substr(0, oriComma)),
			std::stof(oriStr.substr(oriComma + 1, oriStr.find(',', oriComma + 1) - oriComma - 1)),
			std::stof(oriStr.substr(oriStr.find(',', oriComma + 1) + 1))
		);
		camera->Position = position;
		camera->Orientation = orientation;
	} else {
		std::cout << "reached end!\n";
		playingRecording = false;
		recordingFile.close();
	}
}

void Renderer::OpenRecordingFile(bool emptyFile) {
	std::string path = "SceneRecordings/Scene-" + std::to_string(Scene::getCurrSceneIndex()) + ".txt";
	if (std::filesystem::exists(path))
		recordingFile = emptyFile ? std::fstream(path, std::ios::out | std::ios::in | std::ios::trunc) : std::fstream(path);
}