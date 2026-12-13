// Isometric illustration, independent of engine state.
const pins = Array.from({ length: 14 }, (_, i) => 13 + 10 * i)
const tracks = [
  'M0 20 H-45 L-66 -1 H-136', 'M0 30 H-120 L-151 61 H-236',
  'M0 40 H-55 L-106 91 H-240', 'M0 50 H-50 L-103 103 H-131',
  'M0 60 H-35 L-95 120 H-195', 'M0 70 H-15 L-95 150 H-130',
  'M0 80 H-10 L-53 123 V190', 'M0 90 H-4 L-30 116 V210',
  'M0 100 H-4 L-22 118 V240', 'M0 110 L-10 120 V152 L-60 202 V240',
  'M0 120 V195 L-74 269', 'M0 130 H14 V220 L-58 292',
]
export function Processor() {
  return (
    <svg viewBox="0 0 570 250" className="processor" fill="none" aria-hidden="true">
      <defs>
        <linearGradient id="silicon" x2="1" y2="1">
          <stop stopColor="#1e6352"/><stop offset=".55" stopColor="#103c32"/><stop offset="1" stopColor="#071914"/>
        </linearGradient>
        <linearGradient id="face" x2=".7" y2="1">
          <stop stopColor="#2aa67a"/><stop offset=".55" stopColor="#116047"/><stop offset="1" stopColor="#07291e"/>
        </linearGradient>
        <pattern id="grid" width="18" height="18" patternUnits="userSpaceOnUse">
          <path d="M0 18V0H18" stroke="#57efa9" strokeOpacity=".24" strokeWidth=".7"/>
          <circle r="1.2" fill="#71ffd1" opacity=".45"/>
        </pattern>
        <filter id="bloom" x="-80%" y="-80%" width="260%" height="260%">
          <feGaussianBlur stdDeviation="5"/>
        </filter>
      </defs>
      <g transform="translate(295 153) scale(1 .52) rotate(45) translate(-78 -78)">
        <rect x="-350" y="-350" width="880" height="880" fill="url(#grid)" opacity=".45"/>
        {[0,90,180,270].map(angle => (
          <g key={angle} transform={`rotate(${angle} 78 78)`}>
            {tracks.map((d, i) => <path key={i} d={d} stroke="#25d99a" opacity={i%3 ? '.34' : '.74'} strokeWidth={i%3 ? 1 : 1.65}/>)}
            {[[-136,-1],[-131,103],[-130,150],[-35,60],[-120,30],[-10,152],[-195,120]].map(([x,y], i) => (
              <g key={i}>
                <circle cx={x} cy={y} r="7" fill="#00ffa2" filter="url(#bloom)"/>
                <circle cx={x} cy={y} r="2.8" fill="#98ffdb"/>
              </g>
            ))}
          </g>
        ))}
        <rect x="-15" y="-15" width="186" height="186" rx="12" stroke="#38c990" opacity=".55"/>
        <rect width="156" height="156" rx="8" fill="#08221c" stroke="#208866" strokeWidth="2"/>
        {pins.map(p => <path key={p} d={`M${p} 154v11 M154 ${p}h11 M${p} 2v-11 M2 ${p}h-11`} stroke="#61eabb" strokeWidth="3"/>)}
      </g>
      {[144,137,124,115,105,98].map((y,i) => (
        <g key={y} transform={`translate(295 ${y}) scale(1 .52) rotate(45) translate(-78 -78)`}>
          <rect width="156" height="156" rx="9" fill={i===5?'url(#silicon)':'#081f1a'} stroke={i%2?'#7bffd2':'#258062'} strokeWidth="2"/>
          {i===3 && <rect width="156" height="156" rx="8" stroke="#00ff9b" strokeWidth="9" filter="url(#bloom)"/>}
          {i===5 && <>
            <rect x="6" y="6" width="144" height="144" rx="6" stroke="#61dcb1" opacity=".55"/>
            {pins.map(p => <path key={p} d={`M${p} 11v6 M11 ${p}h6 M${p} 145v-6 M145 ${p}h-6`} stroke="#55bf9a" strokeWidth="2"/>)}
            <rect x="22" y="22" width="112" height="112" rx="6" fill="url(#face)" stroke="#54ffc0" strokeWidth="2"/>
            <rect x="27" y="27" width="102" height="102" rx="4" stroke="#77f6cb" opacity=".4"/>
            <path d="M46 54h11v20l18-20h14L67 77l22 25H74L57 81v21H46zm39 0h13l10 15 10-15h13l-16 23 17 25h-14l-10-16-11 16H84l17-25z" transform="translate(-10)" fill="#a1ffdc"/>
          </>}
        </g>
      ))}
    </svg>
  )
}
