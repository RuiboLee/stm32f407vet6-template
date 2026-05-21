"use strict";

const ACK = 0x79;
const NACK = 0x1f;

const CMD_GET = 0x00;
const CMD_GET_ID = 0x02;
const CMD_GO = 0x21;
const CMD_WRITE_MEMORY = 0x31;
const CMD_EXTENDED_ERASE = 0x44;
const CMD_READOUT_UNPROTECT = 0x92;

const DEFAULT_ADDRESS = 0x08000000;

const state = {
  port: null,
  reader: null,
  writer: null,
  readPump: null,
  readBuffer: [],
  readError: null,
  synced: false,
  busy: false,
  fileData: null,
  fileName: "",
  supported: "serial" in navigator && window.isSecureContext,
};

const els = {
  connect: document.querySelector("#connect"),
  disconnect: document.querySelector("#disconnect"),
  info: document.querySelector("#info"),
  flash: document.querySelector("#flash"),
  unprotect: document.querySelector("#unprotect"),
  clearLog: document.querySelector("#clear-log"),
  file: document.querySelector("#file"),
  baud: document.querySelector("#baud"),
  address: document.querySelector("#address"),
  goAddress: document.querySelector("#go-address"),
  timeout: document.querySelector("#timeout"),
  chunkSize: document.querySelector("#chunk-size"),
  erase: document.querySelector("#erase"),
  go: document.querySelector("#go"),
  status: document.querySelector("#status"),
  portName: document.querySelector("#port-name"),
  fileName: document.querySelector("#file-name"),
  progress: document.querySelector("#progress"),
  progressText: document.querySelector("#progress-text"),
  log: document.querySelector("#log"),
  apiWarning: document.querySelector("#api-warning"),
};

function setStatus(kind, text) {
  els.status.className = `pill ${kind}`;
  els.status.textContent = text;
}

function log(message) {
  const time = new Date().toLocaleTimeString();
  els.log.textContent += `[${time}] ${message}\n`;
  els.log.scrollTop = els.log.scrollHeight;
}

function parseNumber(value, label) {
  const trimmed = String(value).trim();
  const parsed = Number.parseInt(trimmed, trimmed.startsWith("0x") || trimmed.startsWith("0X") ? 16 : 10);
  if (!Number.isFinite(parsed)) {
    throw new Error(`${label} is not a valid number`);
  }
  return parsed >>> 0;
}

function hex(value, width = 2) {
  return `0x${value.toString(16).padStart(width, "0")}`;
}

function xorChecksum(bytes) {
  let checksum = 0;
  for (const value of bytes) {
    checksum ^= value;
  }
  return checksum & 0xff;
}

function sleep(ms) {
  return new Promise((resolve) => setTimeout(resolve, ms));
}

function setBusy(busy) {
  state.busy = busy;
  const connected = Boolean(state.port);
  els.connect.disabled = busy || connected || !state.supported;
  els.disconnect.disabled = busy || !connected;
  els.info.disabled = busy || !connected;
  els.flash.disabled = busy || !connected || !state.fileData;
  els.unprotect.disabled = busy || !connected;
  els.file.disabled = busy;
  els.baud.disabled = busy || connected;
  els.timeout.disabled = busy || connected;
  els.chunkSize.disabled = busy;
  els.erase.disabled = busy;
  els.go.disabled = busy;
  els.address.disabled = busy;
  els.goAddress.disabled = busy;
}

function updateFileStatus() {
  if (state.fileData) {
    els.fileName.textContent = `${state.fileName} (${state.fileData.byteLength} bytes)`;
  } else {
    els.fileName.textContent = "No file selected";
  }
  setBusy(state.busy);
}

function setProgress(done, total) {
  els.progress.max = total || 1;
  els.progress.value = done;
  const percent = total ? ((done / total) * 100).toFixed(1) : "0.0";
  els.progressText.textContent = `${done}/${total || 0} bytes (${percent}%)`;
}

async function openPort() {
  if (!("serial" in navigator)) {
    throw new Error("Web Serial is not available. Use Chrome or Edge over localhost/HTTPS.");
  }

  const baudRate = parseNumber(els.baud.value, "Baudrate");
  const timeoutMs = parseNumber(els.timeout.value, "Timeout");
  state.port = await navigator.serial.requestPort();
  await state.port.open({
    baudRate,
    dataBits: 8,
    parity: "even",
    stopBits: 1,
    bufferSize: 4096,
  });

  state.reader = state.port.readable.getReader();
  state.writer = state.port.writable.getWriter();
  state.readBuffer = [];
  state.readError = null;
  state.synced = false;
  state.readPump = pumpReads();
  els.portName.textContent = "Connected";
  log(`Serial opened at ${baudRate} baud, 8E1, timeout ${timeoutMs} ms`);
}

async function pumpReads() {
  try {
    while (state.reader) {
      const result = await state.reader.read();
      if (result.done) {
        break;
      }
      for (const value of result.value) {
        state.readBuffer.push(value);
      }
    }
  } catch (error) {
    state.readError = error;
  }
}

async function closePort() {
  if (!state.port) {
    return;
  }

  try {
    if (state.reader) {
      await state.reader.cancel();
      if (state.readPump) {
        await state.readPump.catch(() => {});
      }
      state.reader.releaseLock();
    }
  } catch (error) {
    log(`Reader close warning: ${error.message}`);
  }

  try {
    if (state.writer) {
      state.writer.releaseLock();
    }
  } catch (error) {
    log(`Writer close warning: ${error.message}`);
  }

  await state.port.close();
  state.port = null;
  state.reader = null;
  state.writer = null;
  state.readPump = null;
  state.readError = null;
  state.readBuffer = [];
  state.synced = false;
  els.portName.textContent = "Not connected";
  log("Serial closed");
}

async function writeBytes(bytes) {
  await state.writer.write(Uint8Array.from(bytes));
}

async function readExact(count, timeoutMs) {
  const deadline = performance.now() + timeoutMs;
  const output = [];

  while (output.length < count) {
    if (state.readError) {
      throw state.readError;
    }

    while (state.readBuffer.length && output.length < count) {
      output.push(state.readBuffer.shift());
    }

    if (output.length >= count) {
      break;
    }

    if (performance.now() >= deadline) {
      break;
    }

    await sleep(4);
  }

  if (output.length !== count) {
    throw new Error(`timeout while reading ${count} byte(s), got ${output.length}`);
  }

  return output;
}

async function waitAck(context, timeoutOverrideMs = null) {
  const timeoutMs = timeoutOverrideMs ?? parseNumber(els.timeout.value, "Timeout");
  const value = (await readExact(1, timeoutMs))[0];
  if (value === ACK) {
    return;
  }
  if (value === NACK) {
    throw new Error(`NACK during ${context}`);
  }
  throw new Error(`unexpected ${hex(value)} during ${context}`);
}

async function syncBootloader() {
  state.readBuffer = [];
  for (let attempt = 1; attempt <= 10; attempt += 1) {
    await writeBytes([0x7f]);
    try {
      await waitAck("sync");
      state.synced = true;
      log(`Bootloader sync OK, attempt ${attempt}`);
      return;
    } catch (error) {
      await sleep(100);
    }
  }
  throw new Error("sync failed. Check BOOT0=1, reset after BOOT0, TX/RX crossing, GND, and UART pins.");
}

async function ensureSynced() {
  if (!state.synced) {
    await syncBootloader();
  }
}

async function sendCommand(command) {
  await writeBytes([command, command ^ 0xff]);
  await waitAck(`command ${hex(command)}`);
}

async function sendAddress(address, context) {
  const bytes = [
    (address >>> 24) & 0xff,
    (address >>> 16) & 0xff,
    (address >>> 8) & 0xff,
    address & 0xff,
  ];
  await writeBytes([...bytes, xorChecksum(bytes)]);
  await waitAck(context);
}

async function getInfo() {
  await sendCommand(CMD_GET);
  const timeoutMs = parseNumber(els.timeout.value, "Timeout");
  const length = (await readExact(1, timeoutMs))[0];
  const payload = await readExact(length + 1, timeoutMs);
  await waitAck("GET response");

  await sendCommand(CMD_GET_ID);
  const idLength = (await readExact(1, timeoutMs))[0];
  const idPayload = await readExact(idLength + 1, timeoutMs);
  await waitAck("GET_ID response");

  let deviceId = 0;
  for (const value of idPayload) {
    deviceId = (deviceId << 8) | value;
  }

  const version = payload[0];
  const commands = payload.slice(1).map((value) => hex(value)).join(" ");
  log(`Bootloader version: ${hex(version)}`);
  log(`Device ID: ${hex(deviceId, 4)}`);
  log(`Commands: ${commands}`);
}

async function massErase() {
  await sendCommand(CMD_EXTENDED_ERASE);
  await writeBytes([0xff, 0xff, 0x00]);
  log("Waiting for erase completion ACK, timeout 60s");
  await waitAck("extended mass erase", 60000);
}

async function writeMemory(address, data) {
  if (data.length < 1 || data.length > 256) {
    throw new Error("write chunk must be 1..256 bytes");
  }

  await sendCommand(CMD_WRITE_MEMORY);
  await sendAddress(address, `write address ${hex(address, 8)}`);

  const count = data.length - 1;
  const checksum = count ^ xorChecksum(data);
  await writeBytes([count, ...data, checksum]);
  await waitAck(`write data ${hex(address, 8)}`);
}

async function go(address) {
  await sendCommand(CMD_GO);
  await sendAddress(address, `go ${hex(address, 8)}`);
  state.synced = false;
}

async function readoutUnprotect() {
  await sendCommand(CMD_READOUT_UNPROTECT);
  log("Waiting for readout-unprotect ACK, timeout 60s");
  await waitAck("readout unprotect mass erase", 60000);
}

async function flashImage() {
  if (!state.fileData) {
    throw new Error("select a .bin file first");
  }

  const address = parseNumber(els.address.value, "Flash address");
  const goAddress = parseNumber(els.goAddress.value, "Go address");
  const chunkSize = parseNumber(els.chunkSize.value, "Chunk size");
  if (chunkSize < 4 || chunkSize > 256 || chunkSize % 4 !== 0) {
    throw new Error("Chunk size must be a 4-byte multiple from 4 to 256");
  }
  if (address % 4 !== 0) {
    throw new Error("Flash address must be 4-byte aligned");
  }

  const data = new Uint8Array(state.fileData);
  setProgress(0, data.length);
  await ensureSynced();

  if (els.erase.checked) {
    log("Mass erasing Flash...");
    await massErase();
    log("Mass erase OK");
  }

  log(`Writing ${data.length} bytes at ${hex(address, 8)}`);
  let written = 0;
  while (written < data.length) {
    const currentAddress = address + written;
    const rawChunk = data.slice(written, written + chunkSize);
    let chunk = rawChunk;
    if (chunk.length % 4 !== 0) {
      const padded = new Uint8Array(chunk.length + (4 - (chunk.length % 4)));
      padded.fill(0xff);
      padded.set(chunk);
      chunk = padded;
    }
    await writeMemory(currentAddress, chunk);
    written += rawChunk.length;
    setProgress(written, data.length);
  }

  log("Write complete");
  if (els.go.checked) {
    log(`Starting at ${hex(goAddress, 8)}`);
    await go(goAddress);
  }
}

async function runTask(label, task) {
  if (state.busy) {
    return;
  }
  setBusy(true);
  setStatus("busy", label);
  try {
    await task();
    setStatus("ok", "Ready");
  } catch (error) {
    state.synced = false;
    setStatus("error", "Error");
    log(`ERROR: ${error.message}`);
  } finally {
    setBusy(false);
  }
}

els.connect.addEventListener("click", () => runTask("Connecting", openPort));
els.disconnect.addEventListener("click", () => runTask("Disconnecting", closePort));
els.info.addEventListener("click", () => runTask("Reading", async () => {
  await ensureSynced();
  await getInfo();
}));
els.flash.addEventListener("click", () => runTask("Flashing", flashImage));
els.unprotect.addEventListener("click", () => runTask("Unlocking", async () => {
  const ok = window.confirm("Readout unprotect mass-erases Flash. Continue?");
  if (!ok) {
    log("Readout unprotect cancelled");
    return;
  }
  await ensureSynced();
  await readoutUnprotect();
  state.synced = false;
  log("Readout unprotect accepted. Reset into bootloader again before flashing.");
}));
els.clearLog.addEventListener("click", () => {
  els.log.textContent = "";
});
els.file.addEventListener("change", async () => {
  const file = els.file.files[0];
  if (!file) {
    state.fileData = null;
    state.fileName = "";
    updateFileStatus();
    return;
  }
  state.fileData = await file.arrayBuffer();
  state.fileName = file.name;
  updateFileStatus();
  setProgress(0, state.fileData.byteLength);
  log(`Selected ${file.name}, ${state.fileData.byteLength} bytes`);
});

if (!("serial" in navigator)) {
  els.apiWarning.hidden = false;
  setStatus("error", "Unsupported");
} else if (!window.isSecureContext) {
  els.apiWarning.hidden = false;
  setStatus("error", "Needs secure context");
} else {
  setStatus("idle", "Idle");
}

els.address.value = `0x${DEFAULT_ADDRESS.toString(16).padStart(8, "0")}`;
els.goAddress.value = `0x${DEFAULT_ADDRESS.toString(16).padStart(8, "0")}`;
updateFileStatus();
