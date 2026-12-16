#pragma once

#include "core/math_types.hpp"

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace aworld {

enum class VmEventType : uint8_t {
	CamCut = 0,
	CamTrack,
	Shake,
	SetLight,
	SetFog,
	Flash,
	MoveActor,
	PlayAnim,
	OpenDoor,
	SpawnBurst,
	ZoneTransition,
	SetBanner
};

struct VmEvent {
	VmEventType type{ VmEventType::SetBanner };
	std::string target;
	glm::vec3 vecA{ 0.0f };
	glm::vec3 vecB{ 0.0f };
	float scalarA{ 0.0f };
	float scalarB{ 0.0f };
	bool flag{ false };
};

enum class OpCode : uint8_t {
	Yield = 0,
	WaitSeconds,
	WaitFlag,
	SetFlag,
	SpawnTask,
	Jump,
	JumpIfFlag,
	EmitEvent,
	Halt
};

struct Instruction {
	OpCode op{ OpCode::Yield };
	float duration{ 0.0f };
	std::string name;
	bool boolArg{ true };
	size_t jumpTarget{ 0 };
	VmEvent event{};
};

struct ScriptProgram {
	std::string name;
	std::vector<Instruction> code;
};

struct TaskInfo {
	uint32_t id{ 0 };
	std::string scriptName;
	size_t ip{ 0 };
	float waitTimer{ 0.0f };
	std::string waitingFlag;
	bool waitingValue{ true };
	bool finished{ false };
};

class ScriptVM {
public:
	void clear();
	void registerScript(ScriptProgram program);
	uint32_t spawnTask(const std::string& scriptName);
	void stopAllTasks();

	void setFlag(const std::string& name, bool value);
	[[nodiscard]] bool getFlag(const std::string& name) const;

	void step(float dt);

	[[nodiscard]] const std::vector<TaskInfo>& tasks() const noexcept { return tasks_; }
	[[nodiscard]] std::vector<VmEvent> consumeEvents();
	[[nodiscard]] size_t activeTaskCount() const noexcept;

private:
	std::unordered_map<std::string, ScriptProgram> programs_;
	std::unordered_map<std::string, bool> flags_;
	std::vector<TaskInfo> tasks_;
	std::vector<VmEvent> eventQueue_;
	uint32_t nextTaskId_{ 1 };
};

} // namespace aworld
