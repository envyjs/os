(function() {
  const windowTitle = 'Boot Log';
  const customHTML = `
    <div style="height:100%; display:flex; flex-direction:column; gap:10px; padding:12px; box-sizing:border-box;">
      <div style="display:flex; align-items:center; justify-content:space-between; gap:12px;">
        <div><strong>Startup messages</strong><small id="bootLogStatus">Recent kernel and device initialization output.</small></div>
        <button id="bootLogRefresh" type="button">Refresh</button>
      </div>
      <pre id="bootLogText" style="flex:1; min-height:0; margin:0; padding:12px; overflow:auto; white-space:pre-wrap; overflow-wrap:anywhere; background:#101116; color:#d8e5f5; font-family:monospace; font-size:13px;">Loading boot log…</pre>
    </div>
  `;
  const logWindow = createWindow(windowTitle, customHTML, 760, 500);
  const logText = logWindow.querySelector('#bootLogText');
  const status = logWindow.querySelector('#bootLogStatus');
  const refresh = logWindow.querySelector('#bootLogRefresh');
  const bootApi = window.kernel && window.kernel.boot;

  function updateLog() {
    if (!bootApi || !bootApi.readLog) {
      logText.textContent = 'The kernel boot log API is unavailable.';
      return;
    }
    const text = bootApi.readLog();
    logText.textContent = text || 'No boot messages have been recorded.';
    if (status) status.textContent = 'Showing the most recent startup messages.';
  }

  if (refresh) refresh.addEventListener('click', updateLog);
  updateLog();
})();
