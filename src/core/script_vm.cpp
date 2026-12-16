#include "core/script_vm.hpp"

#include <algorithm>

namespace aworld {

void ScriptVM::clear() {
	programs_.clear();
	flags_.clear();
	tasks_.clear();
	eventQueue_.clear();
	nextTaskId_ = 1;
}

void ScriptVM::registerScript(ScriptProgram program) {
	const std::string key = program.name;
	programs_[key] = std::move(program);
}

uint32_t ScriptVM::spawnTask(const std::string& scriptName) {
	if (programs_.find(scriptName) == programs_.end()) {
		return 0;
	}
	TaskInfo info;
	info.id = nextTaskId_++;
	info.scriptName = scriptName;
	tasks_.push_back(std::move(info));
	return tasks_.back().id;
}

void ScriptVM::stopAllTasks() {
	tasks_.clear();
}

void ScriptVM::setFlag(const std::string& name, bool value) {
	flags_[name] = value;
}

bool ScriptVM::getFlag(const std::string& name) const {
	auto it = flags_.find(name);
	return it != flags_.end() ? it->second : false;
}

void ScriptVM::step(float dt) {
	for (size_t idx = 0; idx < tasks_.size(); ++idx) {
		if (tasks_[idx].finished) {
			continue;
		}
		auto progIt = programs_.find(tasks_[idx].scriptName);
		if (progIt == programs_.end()) {
			tasks_[idx].finished = true;
			continue;
		}
		const auto& code = progIt->second.code;
		float remainingDt = std::max(0.0f, dt);

		if (tasks_[idx].waitTimer > 0.0f) {
			if (tasks_[idx].waitTimer > remainingDt) {
				tasks_[idx].waitTimer -= remainingDt;
				continue;
			}
			remainingDt -= tasks_[idx].waitTimer;
			tasks_[idx].waitTimer = 0.0f;
		}

		if (!tasks_[idx].waitingFlag.empty()) {
			if (getFlag(tasks_[idx].waitingFlag) != tasks_[idx].waitingValue) {
				continue;
			}
			tasks_[idx].waitingFlag.clear();
		}

		constexpr int kMaxStepsPerTick = 64;
		int steps = 0;
		while (!tasks_[idx].finished && tasks_[idx].ip < code.size() && steps < kMaxStepsPerTick) {
			++steps;
			const Instruction& ins = code[tasks_[idx].ip];
			switch (ins.op) {
			case OpCode::Yield:
				++tasks_[idx].ip;
				steps = kMaxStepsPerTick;
				break;
			case OpCode::WaitSeconds:
				++tasks_[idx].ip;
				if (ins.duration > remainingDt) {
					tasks_[idx].waitTimer = ins.duration - remainingDt;
					remainingDt = 0.0f;
					steps = kMaxStepsPerTick;
				} else {
					remainingDt -= std::max(0.0f, ins.duration);
				}
				break;
			case OpCode::WaitFlag:
				if (getFlag(ins.name) != ins.boolArg) {
					tasks_[idx].waitingFlag = ins.name;
					tasks_[idx].waitingValue = ins.boolArg;
					++tasks_[idx].ip;
					steps = kMaxStepsPerTick;
				} else {
					++tasks_[idx].ip;
				}
				break;
			case OpCode::SetFlag:
				setFlag(ins.name, ins.boolArg);
				++tasks_[idx].ip;
				break;
			case OpCode::SpawnTask:
				spawnTask(ins.name);
				++tasks_[idx].ip;
				break;
			case OpCode::Jump:
				tasks_[idx].ip = ins.jumpTarget;
				break;
			case OpCode::JumpIfFlag:
				if (getFlag(ins.name) == ins.boolArg) {
					tasks_[idx].ip = ins.jumpTarget;
				} else {
					++tasks_[idx].ip;
				}
				break;
			case OpCode::EmitEvent:
				eventQueue_.push_back(ins.event);
				++tasks_[idx].ip;
				break;
			case OpCode::Halt:
				tasks_[idx].finished = true;
				break;
			}
		}

		if (tasks_[idx].ip >= code.size()) {
			tasks_[idx].finished = true;
		}
	}

	tasks_.erase(
		std::remove_if(tasks_.begin(), tasks_.end(), [](const TaskInfo& t) { return t.finished; }),
		tasks_.end());
}

std::vector<VmEvent> ScriptVM::consumeEvents() {
	std::vector<VmEvent> out;
	out.swap(eventQueue_);
	return out;
}

size_t ScriptVM::activeTaskCount() const noexcept {
	return tasks_.size();
}

} // namespace aworld
