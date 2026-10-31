#pragma once

#include <vector>
#include <filesystem>
#include <string>
#include <string_view>
#include <cstdint>

enum class XrayExposureMode : uint8_t
{
	Any,
	Frontal,
	Panoramic,
	Count
};

std::string_view GetXrayExposureModeStr(XrayExposureMode mode);
XrayExposureMode ParseXrayExposureMode(std::string_view value);

struct Curve
{
	std::string label;
	std::vector<float> xData;
	std::vector<float> yData;
	float voltage = {1.f};
};

struct XrayDevice
{
	std::string name;
	std::string information;
	std::string manualFile;
	std::string model; // общая модель для вариантов номограммы одного аппарата
	XrayExposureMode exposureMode = XrayExposureMode::Any;
	std::vector<Curve> curveVector;
	float electricPower = {1.f};
	float voltageMaximum = {200.f};
	float currentMinimum = {0.1f};
	float currentMaximum = {1.f};
	float focusDistanceDefault = {700.f};
	float focalSpotSize = {1.f};
	float beamAngleX = {40.f}; // угол раскрытия пучка вдоль оси трубки, градусы
	float beamAngleY = {60.f}; // поперёк оси трубки, 360 — панорамный
	float exposureMultiplier = {1.f};
	bool currentAdjustment = {true};
};

class ResourceManager
{
public:
	std::vector<XrayDevice> LoadDevices(const std::filesystem::path &pathToDevices);
};
