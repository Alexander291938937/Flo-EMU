import { createInterface } from "node:readline";
import { createHash } from "node:crypto";
import { Machine, firmwareHashes, startBinary, parseBinary } from "./core.mjs";

let machine;
let tape;
let firmware;

function registers() {
  const { a, b, d, x, y, s, u, pc, dp, cc, state } = machine.cpu;
  return { a, b, d, x, y, s, u, pc, dp, cc, state,
           cycles: machine.bus.cycles, frames: machine.screen.frames };
}

function newMachine() {
  return firmware
    ? new Machine(0, { firmware, monitorPullUp: true })
    : new Machine(123);
}

function execute({ command, data, address, count, value, direct }) {
  switch (command) {
    case "init":
      if (data !== null) {
        firmware = new Uint8Array(Buffer.from(data, "base64"));
        const hash = createHash("sha256").update(firmware).digest("hex");
        if (!firmwareHashes.includes(hash)) throw Error("ROM PC128 non riconosciuta");
      }
      machine = newMachine();
      break;
    case "reset":
      machine.reset();
      break;
    case "step":
      for (let i = 0; i < count; i++) machine.step();
      break;
    case "program": {
      const bytes = Buffer.from(data, "base64");
      for (let i = 0; i < bytes.length; i++) machine.bus.write(address + i, bytes[i]);
      machine.cpu.pc = address;
      break;
    }
    case "until":
      for (let i = 0; i < count && machine.cpu.pc !== address; i++) machine.step();
      if (machine.cpu.pc !== address) throw Error("Limite di passi raggiunto");
      break;
    case "frames":
      for (let i = 0; i < count; i++) machine.runFrame(undefined, false);
      break;
    case "peek":
      return machine.bus.peek(address);
    case "read":
      return machine.bus.read(address);
    case "write":
      machine.bus.write(address, value);
      return null;
    case "memory": {
      const bytes = Buffer.alloc(count);
      for (let i = 0; i < count; i++) bytes[i] = machine.bus.peek(address + i);
      return bytes.toString("base64");
    }
    case "mount": {
      const bytes = new Uint8Array(Buffer.from(data, "base64"));
      if (direct) {
        parseBinary(bytes);
        const next = newMachine();
        startBinary(next, bytes);
        next.tape.mount(bytes);
        machine = next;
      } else {
        machine.tape.mount(bytes);
      }
      tape = bytes;
      break;
    }
    case "play":
    case "stop":
    case "rewind":
      if (!tape) throw Error("Nessuna cassetta inserita");
      if (command === "rewind") machine.tape.position = 0;
      machine.tape.playing = command === "play";
      break;
    case "key":
      machine.bus.keyboard.setKey(address, count, value);
      return null;
    case "registers":
      break;
    default:
      throw Error("Comando sconosciuto");
  }
  return registers();
}

const lines = createInterface({ input: process.stdin, crlfDelay: Infinity });
for await (const line of lines) {
  try {
    console.log(JSON.stringify({ result: execute(JSON.parse(line)) }));
  } catch (error) {
    console.log(JSON.stringify({ error: error.message }));
  }
}
