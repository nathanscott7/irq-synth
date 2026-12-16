// IRQ & BitLoom Local Ableton Link WebSocket Bridge
// Usage:
//   npm install abletonlink ws
//   node link-bridge.js
// Then click "Link" -> "Connect Bridge" (ws://localhost:20880) in IRQ or BitLoom.

const AbletonLink = require('abletonlink');
const { WebSocketServer } = require('ws');

const PORT = Number(process.env.PORT || 20880);
const link = new AbletonLink(120, 4, true);
const wss = new WebSocketServer({ port: PORT });

link.startUpdate(30, (beat, phase, bpm) => {
  const payload = JSON.stringify({
    type: 'link',
    bpm,
    beat,
    phase,
    quantum: link.quantum,
    peers: link.getNumPeers(),
    playing: link.isPlaying
  });
  wss.clients.forEach((client) => {
    if (client.readyState === 1) client.send(payload);
  });
});

wss.on('connection', (ws) => {
  ws.on('message', (raw) => {
    try {
      const msg = JSON.parse(raw);
      if (typeof msg.bpm === 'number') link.bpm = Math.max(20, Math.min(300, msg.bpm));
      if (typeof msg.quantum === 'number') link.quantum = Math.max(1, Math.min(16, msg.quantum));
      if (typeof msg.playing === 'boolean') link.isPlaying = msg.playing;
    } catch (_) {}
  });
});

console.log(`IRQ / BitLoom Ableton Link Bridge listening on ws://localhost:${PORT}`);
