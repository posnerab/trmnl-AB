const { calculateMamish } = require('./vendor/weather-mamish/score.js');

function applyMamish(payload, weather, now) {
  const result = calculateMamish(weather, { now });
  if (result.unavailable) return payload;
  const nextAt = Math.min(Date.parse(payload.next_transition_at), result.expiresAt);
  return {
    ...payload,
    next_transition_at: new Date(nextAt).toISOString(),
    mamish: {
      score: result.score, label: result.shortLabel, observedAt: result.observedAt,
      feels_like: Math.round(result.feelsLike), gauge: gauge(result.score)
    }
  };
}

function gauge(score) {
  return `<svg xmlns="http://www.w3.org/2000/svg" width="58" height="58" viewBox="0 0 60 60" role="img" aria-label="Clothing score ${score} out of 100">
    <circle cx="30" cy="30" r="26" fill="none" stroke="black"/>
    <circle cx="30" cy="30" r="26" fill="none" stroke="black" stroke-width="5" pathLength="100" stroke-dasharray="${score} 100" transform="rotate(-90 30 30)"/>
    <text x="30" y="31" text-anchor="middle" dominant-baseline="central" fill="black" font-family="sans-serif" font-size="23" font-weight="700">${score}</text>
  </svg>`;
}
module.exports = { applyMamish };
