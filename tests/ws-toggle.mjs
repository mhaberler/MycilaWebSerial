const URL = process.env.WEBSERIAL_WS ?? 'ws://10.100.100.74/webserialws';

const ws = new WebSocket(URL);
const lines = [];

ws.addEventListener('open', () => {
  console.log('connected');
  setTimeout(() => {
    console.log('>> log serial');
    ws.send('log serial');
  }, 2000);
  setTimeout(() => {
    console.log('>> log both');
    ws.send('log both');
  }, 5000);
  setTimeout(() => {
    console.log('--- last 20 lines ---');
    console.log(lines.slice(-20).join('\n'));
    ws.close();
    process.exit(lines.some(l => l.includes('[LOGGER] webserial received:')) ? 0 : 1);
  }, 9000);
});

ws.addEventListener('message', (event) => {
  if (event.data === 'pong') return;
  const line = String(event.data);
  lines.push(line);
  console.log('<<', line);
});

ws.addEventListener('error', (event) => {
  console.error('ws error', event.message ?? event);
  process.exit(2);
});
