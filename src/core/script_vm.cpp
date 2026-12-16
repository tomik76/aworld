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
	// Snapshot count so newly spawned tasks start on the next iteration cleanly or run within budget
	for (size_t idx = 0; idx < tasks_.size(); ++idx) {
		TaskInfo& task = tasks_[idx];
		if (task.finished) {
			continue;
		}
		auto progIt = programs_.find(task.scriptName);
		if (progIt == programs_.end()) {
			task.finished = true;
			continue;
		}
		const auto& code = progIt->second.code;

		if (task.waitTimer > 0.0f) {
			task.waitTimer = std::max(0.0f, task.waitTimer - dt);
			if (task.waitTimer > 0.0f) {
				continue;
			}
		}

		if (!task.waitingFlag.empty()) {
			if (getFlag(task.waitingFlag) != task.waitingValue) {
				continue;
			}
			task.waitingFlag.clear();
		}

		constexpr int kMaxStepsPerTick = 64;
		int steps = 0;
		while (!task.finished && task.ip < code.size() && steps < kMaxStepsPerTick) {
			++steps;
			const Instruction& ins = code[task.ip];
			switch (ins.op) {
			case OpCode::Yield:
				++task.ip;
				steps = kMaxStepsPerTick; // yield until next tick
				break;
			case OpCode::WaitSeconds:
				task.waitTimer = ins.duration;
				++task.ip;
				if (task.waitTimer > 0.0f) {
					steps = kMaxStepsPerTick;
				}
				break;
			case OpCode::WaitFlag:
				if (getFlag(ins.name) != ins.boolArg) {
					task.waitingFlag = ins.name;
					task.waitingValue = ins.boolArg;
					++task.ip;
					steps = kMaxStepsPerTick;
				} else {
					++task.ip;
				}
				break;
			case OpCode::SetFlag:
				setFlag(ins.name, ins.boolArg);
				++task.ip;
				break;
			case OpCode::SpawnTask:
				spawnTask(ins.name);
				++task.ip;
				break;
			case OpCode::Jump:
				task.ip = ins.jumpTarget;
				break;
			case OpCode::JumpIfFlag:
				if (getFlag(ins.name) == ins.boolArg) {
					task.ip = ins.jumpTarget;
				} else {
					++task.ip;
				}
				break;
			case OpCode::EmitEvent:
				eventQueue_.push_back(ins.event);
				++task.ip;
				break;
			case OpCode::Halt:
				task.finished = true;
				break;
			}
		}

		if (task.ip >= code.size()) {
			task.finished = true;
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
