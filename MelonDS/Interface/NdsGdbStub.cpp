//melonDS can be controlled by an external debugger (GDB), and calls this class before each instruction then.
//MesenCE has its own debugger: this replaces the connection to GDB (../src/debug/GdbStub.h).
#include "NdsEngine.h"
#include "debug/GdbStub.h"

namespace Gdb
{

	GdbStub::GdbStub(StubCallbacks* cb) : Cb(cb), ServerSA(nullptr), ClientSA(nullptr), Port(0), SockFd(0), ConnFd(0), Stat(TgtStatus::None), CurBkpt(0), CurWatchpt(0), StatFlag(false), NoAck(false), Cmdlen(0)
	{
	}

	GdbStub::~GdbStub()
	{
	}

	bool GdbStub::Init(int port)
	{
		return true;
	}

	void GdbStub::Close()
	{
	}

	StubState GdbStub::Enter(bool stay, TgtStatus stat, u32 arg, bool wait_for_conn)
	{
		return StubState::None;
	}

	StubState GdbStub::CheckBkpt(u32 addr, bool enter, bool stay)
	{
		ARM* cpu = static_cast<ARM*>(Cb);
		static_cast<NdsEngine&>(cpu->NDS).ProcessInstruction(cpu->Num);
		return StubState::CheckNoHit;
	}

}
