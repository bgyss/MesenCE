//What melonDS asks from the program that uses it (see ../src/Platform.h)
#include <chrono>
#include <condition_variable>
#include <cstdarg>
#include <cstdio>
#include <functional>
#include <mutex>
#include <thread>
#include "NdsEngine.h"
#include "Platform.h"

namespace melonDS::Platform
{

	void SignalStop(StopReason reason, void* userdata)
	{
		((NdsPlatformContext*)userdata)->PoweredOff = true;
	}

	void Log(LogLevel level, const char* fmt, ...)
	{
		//The messages don't say which console they come from: they are only useful to debug the engine itself
#ifdef NDS_LOG
		va_list args;
		va_start(args, fmt);
		vfprintf(stderr, fmt, args);
		va_end(args);
#endif
	}

	//Threads (the 3D picture can be drawn by a second thread)
	struct Thread
	{
		std::thread Handle;
	};

	Thread* Thread_Create(std::function<void()> func)
	{
		return new Thread { std::thread(func) };
	}

	void Thread_Wait(Thread* thread)
	{
		if(thread->Handle.joinable()) {
			thread->Handle.join();
		}
	}

	void Thread_Free(Thread* thread)
	{
		if(thread->Handle.joinable()) {
			thread->Handle.detach();
		}
		delete thread;
	}

	struct Semaphore
	{
		std::mutex Lock;
		std::condition_variable Signal;
		int Count = 0;
	};

	Semaphore* Semaphore_Create()
	{
		return new Semaphore();
	}

	void Semaphore_Free(Semaphore* sema)
	{
		delete sema;
	}

	void Semaphore_Reset(Semaphore* sema)
	{
		std::unique_lock<std::mutex> lock(sema->Lock);
		sema->Count = 0;
	}

	void Semaphore_Wait(Semaphore* sema)
	{
		std::unique_lock<std::mutex> lock(sema->Lock);
		sema->Signal.wait(lock, [=] { return sema->Count > 0; });
		sema->Count--;
	}

	bool Semaphore_TryWait(Semaphore* sema, int timeout_ms)
	{
		std::unique_lock<std::mutex> lock(sema->Lock);
		if(!sema->Signal.wait_for(lock, std::chrono::milliseconds(timeout_ms), [=] { return sema->Count > 0; })) {
			return false;
		}
		sema->Count--;
		return true;
	}

	void Semaphore_Post(Semaphore* sema, int count)
	{
		std::unique_lock<std::mutex> lock(sema->Lock);
		sema->Count += count;
		sema->Signal.notify_all();
	}

	struct Mutex
	{
		std::mutex Lock;
	};

	Mutex* Mutex_Create()
	{
		return new Mutex();
	}

	void Mutex_Free(Mutex* mutex)
	{
		delete mutex;
	}

	void Mutex_Lock(Mutex* mutex)
	{
		mutex->Lock.lock();
	}

	void Mutex_Unlock(Mutex* mutex)
	{
		mutex->Lock.unlock();
	}

	bool Mutex_TryLock(Mutex* mutex)
	{
		return mutex->Lock.try_lock();
	}

	void Sleep(u64 usecs)
	{
		std::this_thread::sleep_for(std::chrono::microseconds(usecs));
	}

	u64 GetMSCount()
	{
		return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
	}

	u64 GetUSCount()
	{
		return std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
	}

	//Microphone: silence, or a noise like when somebody blows in it
	void Mic_Start(void* userdata)
	{
	}

	void Mic_Stop(void* userdata)
	{
	}

	int Mic_ReadInput(s16* data, int maxlength, void* userdata)
	{
		NdsPlatformContext* context = (NdsPlatformContext*)userdata;
		for(int i = 0; i < maxlength; i++) {
			if(context->BlowInMicrophone) {
				//xorshift: the same noise each time, for the movies and the save states
				uint32_t& noise = context->MicrophoneNoise;
				noise ^= noise << 13;
				noise ^= noise >> 17;
				noise ^= noise << 5;
				data[i] = (s16)(noise >> 16);
			} else {
				data[i] = 0;
			}
		}
		return maxlength;
	}

	//The save memory is read by MesenCE when it's needed (NdsCore::GetMemory)
	void WriteNDSSave(const u8* savedata, u32 savelen, u32 writeoffset, u32 writelen, void* userdata)
	{
		((NdsPlatformContext*)userdata)->SaveMemoryWritten = true;
	}

	void WriteGBASave(const u8* savedata, u32 savelen, u32 writeoffset, u32 writelen, void* userdata)
	{
	}

	void WriteFirmware(const Firmware& firmware, u32 writeoffset, u32 writelen, void* userdata)
	{
	}

	void WriteDateTime(int year, int month, int day, int hour, int minute, int second, void* userdata)
	{
	}

	//Files: only used for the memory cards of homebrew programs and for the DSi, which aren't supported
	FileHandle* OpenFile(const std::string& path, FileMode mode)
	{
		return nullptr;
	}

	FileHandle* OpenLocalFile(const std::string& path, FileMode mode)
	{
		return nullptr;
	}

	bool FileExists(const std::string& name)
	{
		return false;
	}

	bool LocalFileExists(const std::string& name)
	{
		return false;
	}

	bool CloseFile(FileHandle* file)
	{
		return false;
	}

	bool IsEndOfFile(FileHandle* file)
	{
		return true;
	}

	bool FileReadLine(char* str, int count, FileHandle* file)
	{
		return false;
	}

	bool FileSeek(FileHandle* file, s64 offset, FileSeekOrigin origin)
	{
		return false;
	}

	void FileRewind(FileHandle* file)
	{
	}

	u64 FileRead(void* data, u64 size, u64 count, FileHandle* file)
	{
		return 0;
	}

	bool FileFlush(FileHandle* file)
	{
		return false;
	}

	u64 FileWrite(const void* data, u64 size, u64 count, FileHandle* file)
	{
		return 0;
	}

	u64 FileWriteFormatted(FileHandle* file, const char* fmt, ...)
	{
		return 0;
	}

	u64 FileLength(FileHandle* file)
	{
		return 0;
	}

	//Wireless: nobody answers
	void MP_Begin(void* userdata)
	{
	}

	void MP_End(void* userdata)
	{
	}

	int MP_SendPacket(u8* data, int len, u64 timestamp, void* userdata)
	{
		return 0;
	}

	int MP_RecvPacket(u8* data, u64* timestamp, void* userdata)
	{
		return 0;
	}

	int MP_SendCmd(u8* data, int len, u64 timestamp, void* userdata)
	{
		return 0;
	}

	int MP_SendReply(u8* data, int len, u64 timestamp, u16 aid, void* userdata)
	{
		return 0;
	}

	int MP_SendAck(u8* data, int len, u64 timestamp, void* userdata)
	{
		return 0;
	}

	int MP_RecvHostPacket(u8* data, u64* timestamp, void* userdata)
	{
		return 0;
	}

	u16 MP_RecvReplies(u8* data, u64 timestamp, u16 aidmask, void* userdata)
	{
		return 0;
	}

	int Net_SendPacket(u8* data, int len, void* userdata)
	{
		return 0;
	}

	int Net_RecvPacket(u8* data, void* userdata)
	{
		return 0;
	}

	//DSi
	void Camera_Start(int num, void* userdata)
	{
	}

	void Camera_Stop(int num, void* userdata)
	{
	}

	void Camera_CaptureFrame(int num, u32* frame, int width, int height, bool yuv, void* userdata)
	{
	}

	AACDecoder* AAC_Init()
	{
		return nullptr;
	}

	void AAC_DeInit(AACDecoder* dec)
	{
	}

	bool AAC_Configure(AACDecoder* dec, int frequency, int channels)
	{
		return false;
	}

	bool AAC_DecodeFrame(AACDecoder* dec, const void* input, int inputlen, void* output, int outputlen)
	{
		return false;
	}

	//Accessories for the GBA slot
	bool Addon_KeyDown(KeyType type, void* userdata)
	{
		return false;
	}

	void Addon_RumbleStart(u32 len, void* userdata)
	{
	}

	void Addon_RumbleStop(void* userdata)
	{
	}

	float Addon_MotionQuery(MotionQueryType type, void* userdata)
	{
		return 0;
	}

}
