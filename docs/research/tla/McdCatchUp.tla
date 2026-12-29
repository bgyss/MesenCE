----------------------------- MODULE McdCatchUp -----------------------------
(***************************************************************************)
(* Model of MesenCE's Sega CD main/sub CPU catch-up and its deferred        *)
(* gate-array register writes.  This is a model of the *code*:              *)
(*                                                                         *)
(*   McdUnit::Run                 Core/MD/Mcd/McdUnit.cpp (catch-up loop)   *)
(*   McdUnit::ApplyDeferredWrites McdUnit.cpp                               *)
(*   McdUnit::SubWrite            McdUnit.cpp ($FF8000-$FF802F branch)      *)
(*   MdMemoryManager              calls Run(masterClock) before every main  *)
(*                                access to the Sega CD's registers         *)
(*                                                                         *)
(* Time is in master clocks.  The main CPU makes register accesses at       *)
(* increasing times.  Before each one the emulator runs the sub CPU until   *)
(* its clock reaches the main CPU's (Run), one whole instruction at a time, *)
(* so the last instruction can end past the main CPU.  A sub write to the   *)
(* main-visible registers that lands past the catch-up target is held in a  *)
(* small queue (_deferred, MaxDeferred entries) and applied when the main   *)
(* CPU reaches its time; with the queue full it is applied at once.  A sub  *)
(* instruction makes up to MaxWrites register writes, at distinct times     *)
(* inside the instruction (a 68000 MOVEM.L to the communication registers   *)
(* makes up to 16 word writes; MOVE.L makes 2).                             *)
(*                                                                         *)
(* Property (the hardware's behaviour: both CPUs share one register file):  *)
(* every main-CPU read returns the value of the latest write, by either     *)
(* CPU, at or before the read's time.  Sub-CPU reads are not modelled: the  *)
(* catch-up lets them run up to one instruction ahead of the main CPU's     *)
(* writes, a documented approximation (findings S5).                        *)
(*                                                                         *)
(* Defer = FALSE models the code before the deferral (the MegaRace freeze,  *)
(* findings S5): TLC finds the violation.                                   *)
(***************************************************************************)
EXTENDS Naturals, Sequences, FiniteSets

CONSTANTS
    MaxTime,      \* last time at which the main CPU makes an access
    MaxGap,       \* most master clocks between two main-CPU accesses
    MaxInstrLen,  \* longest sub instruction, in master clocks
    MaxWrites,    \* most register writes in one sub instruction
    MaxDeferred,  \* McdUnit::MaxDeferredWrites
    Defer,        \* TRUE: writes past the target are deferred (current code)
    Regs          \* the registers written (a few of $FF8000-$FF802F)

\* A write: its time, register and source. Init is the power-on value.
Init0 == [t |-> 0, r |-> 0, src |-> "init"]
\* Time order. At equal times the sub write comes first: Run applies sub writes at the target
\* time before the main CPU's own access.
Key(w) == 2 * w.t + (IF w.src = "main" THEN 1 ELSE 0)

VARIABLES
    mclk,      \* time of the main CPU's last access
    sclk,      \* McdUnit::_subClock
    target,    \* McdUnit::_catchUpTarget
    phase,     \* "idle" or "catchup" (inside Run, before the main access is made)
    op,        \* the main access being made: [t, kind, r]
    deferred,  \* McdUnit::_deferred, in insertion order
    val,       \* the register file: the write each register holds
    issued,    \* the writes that can still decide a main read (for the property): per register the
               \* latest one at or before mclk, and every one after it
    readBad,   \* a main read returned something other than the latest write
    disorder   \* a write was applied over a later one

vars == << mclk, sclk, target, phase, op, deferred, val, issued, readBad, disorder >>

TypeOK ==
    /\ mclk \in 0..MaxTime /\ sclk \in Nat /\ target \in Nat
    /\ phase \in {"idle", "catchup"}
    /\ Len(deferred) <= MaxDeferred
    /\ readBad \in BOOLEAN /\ disorder \in BOOLEAN

\* Apply one write to the register file, noting a write applied over a later one.
Apply(st, w) ==
    [st EXCEPT !.val = [@ EXCEPT ![w.r] = w],
               !.disorder = @ \/ Key(w) < Key(st.val[w.r])]

RECURSIVE ApplySeq(_, _)
ApplySeq(st, s) == IF s = << >> THEN st ELSE ApplySeq(Apply(st, Head(s)), Tail(s))

\* The times of a set in increasing order.
RECURSIVE Sorted(_)
Sorted(S) == IF S = {} THEN << >>
             ELSE LET m == CHOOSE x \in S : \A y \in S : x <= y
                  IN << m >> \o Sorted(S \ {m})

\* McdUnit::SubWrite for each of an instruction's writes, in time order: deferred while
\* past the target and the queue has room, otherwise applied at once.
RECURSIVE SubWrites(_, _)
SubWrites(st, ws) ==
    IF ws = << >> THEN st
    ELSE LET w == Head(ws)
             next == IF Defer /\ w.t > target /\ Len(st.deferred) < MaxDeferred
                     THEN [st EXCEPT !.deferred = Append(@, w)]
                     ELSE Apply(st, w)
         IN SubWrites(next, Tail(ws))

\* The latest write to r at or before time m, by either CPU (the hardware's value).
Latest(r, m) ==
    LET ws == {w \in issued : w.r = r /\ w.t <= m}
    IN IF ws = {} THEN Init0
       ELSE CHOOSE w \in ws : \A x \in ws : Key(x) <= Key(w)

\* Drop writes no later read can return: main reads come at times after m, so of the writes at or
\* before m only the latest per register matters.
Prune(ws, m) ==
    {w \in ws : w.t > m \/ \A x \in ws : (x.r = w.r /\ x.t <= m) => Key(x) <= Key(w)}

Init ==
    /\ mclk = 0 /\ sclk = 0 /\ target = 0
    /\ phase = "idle"
    /\ op = [t |-> 0, kind |-> "read", r |-> CHOOSE r \in Regs : TRUE]
    /\ deferred = << >>
    /\ val = [r \in Regs |-> Init0]
    /\ issued = {}
    /\ readBad = FALSE
    /\ disorder = FALSE

\* MdMemoryManager -> McdUnit::Run(m): set the target, apply the deferred writes now due.
MainStart ==
    /\ phase = "idle"
    /\ \E g \in 1..MaxGap, kind \in {"read", "write"}, r \in Regs :
        LET m == mclk + g
            due == SelectSeq(deferred, LAMBDA w : w.t <= m)
            st == ApplySeq([val |-> val, disorder |-> disorder], due)
        IN /\ m <= MaxTime
           /\ target' = m
           /\ op' = [t |-> m, kind |-> kind, r |-> r]
           /\ deferred' = SelectSeq(deferred, LAMBDA w : w.t > m)
           /\ val' = st.val
           /\ disorder' = st.disorder
           /\ phase' = "catchup"
    /\ UNCHANGED << mclk, sclk, issued, readBad >>

\* One sub instruction (Run's loop body, _cpu.Step()): it starts before the target and may end
\* after it. Its writes are at distinct times inside it.
SubStep ==
    /\ phase = "catchup" /\ sclk < target
    /\ \E d \in 1..MaxInstrLen :
        \E S \in SUBSET ((sclk + 1)..(sclk + d)) :
            /\ Cardinality(S) <= MaxWrites
            /\ \E f \in [S -> Regs] :
                LET ws == [i \in 1..Len(Sorted(S)) |->
                              [t |-> Sorted(S)[i], r |-> f[Sorted(S)[i]], src |-> "sub"]]
                    st == SubWrites([val |-> val, deferred |-> deferred, disorder |-> disorder], ws)
                IN /\ sclk' = sclk + d
                   /\ val' = st.val
                   /\ deferred' = st.deferred
                   /\ disorder' = st.disorder
                   /\ issued' = issued \cup {ws[i] : i \in 1..Len(ws)}
    /\ UNCHANGED << mclk, target, phase, op, readBad >>

\* Run returned (the sub CPU reached the target): the main CPU makes its access.
MainFinish ==
    /\ phase = "catchup" /\ sclk >= target
    /\ IF op.kind = "write"
       THEN LET w == [t |-> op.t, r |-> op.r, src |-> "main"]
                st == Apply([val |-> val, disorder |-> disorder], w)
            IN /\ val' = st.val /\ disorder' = st.disorder
               /\ issued' = Prune(issued \cup {w}, op.t)
               /\ UNCHANGED readBad
       ELSE /\ readBad' = (readBad \/ val[op.r] # Latest(op.r, op.t))
            /\ issued' = Prune(issued, op.t)
            /\ UNCHANGED << val, disorder >>
    /\ mclk' = op.t
    /\ phase' = "idle"
    /\ UNCHANGED << sclk, target, op, deferred >>

Done == phase = "idle" /\ mclk + 1 > MaxTime /\ UNCHANGED vars

Next == MainStart \/ SubStep \/ MainFinish \/ Done

Spec == Init /\ [][Next]_vars

\* Every main-CPU read returns the latest write in time order.
MainReadsInTimeOrder == ~readBad

\* No write is applied over a write made later.
WritesInTimeOrder == ~disorder

\* Deferred writes are never due: Run applies each one when the main CPU reaches its time.
DeferredInFuture == phase = "idle" => \A i \in 1..Len(deferred) : deferred[i].t > mclk
=============================================================================
