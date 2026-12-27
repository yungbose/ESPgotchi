"""The drawings, as SVG with their own small animations. They stand still for people who ask for less motion."""
from pathlib import Path
from pixels import TALL, cells
ROOT = Path(__file__).resolve().parents[2]
LCD, SHADE, LINE, INK, FRAME = '#a6b48c', '#8f9c76', '#96a37d', '#262e1a', '#0b0b0d'
COAT = ('#f0e8de', '#96522a', '#4a4654', '#2c2934')
SANS = "font-family=\"-apple-system,'Segoe UI',Roboto,Helvetica,Arial,sans-serif\""

def dots(on, x, y, k, gap=1.):
    return ''.join(f'M{x+a*k:g} {y+b*k:g}h{k-gap:g}v{k-gap:g}h-{k-gap:g}z' for a, b in on)
def words(text, x, y, k, gap=1., lift=.45, centre=False):
    on, wide = cells(text); x -= wide*k/2 if centre else 0
    return f'<path fill="{SHADE}" d="{dots(on, x+k*lift, y+k*lift, k, gap)}"/><path fill="{INK}" d="{dots(on, x, y, k, gap)}"/>'
def svg(w, h, body, label, style=''):
    return (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {w} {h}" width="{w}" height="{h}" role="img" aria-label="{label}"><title>{label}</title>'
            f'<style>{style}@media (prefers-reduced-motion:reduce){{*{{animation:none!important}}.go{{display:none}}}}</style>{body}</svg>\n')
def card(w, h, r=36): return f'<rect width="{w}" height="{h}" rx="{r}" fill="{LCD}"/>'

def title(name):
    """The name on her LCD, and the top of her head over its bottom edge."""
    W, H, k = 720, 128, 7.; rows = (ROOT/'design/sprite.txt').read_text().split(); _, wide = cells(name); dog, gap, pad = 5., 34, 30
    k = min(k, (W-2*pad-gap-36*dog)/wide); left = (W-(wide*k+gap+36*dog))/2; y = (H-TALL*k)/2+k*.6; at = left+wide*k+gap; top = H-18*dog-2
    her = [(x, j) for j, r in enumerate(rows) for x, c in enumerate(r) if c == '#']; eyes = {(x, j) for x, j in her if 9 <= j <= 12 and 11 <= x <= 24}
    pupils = [(x, j) for x, j in her if (x, j) in eyes and (x in (12, 13, 22, 23) or 14 > x > 11 or 24 > x > 21) and 9 < j < 12]
    rest = [p for p in her if p not in pupils]
    style = ('.up{animation:up 9s cubic-bezier(.3,.9,.4,1) infinite}@keyframes up{0%,78%,94%,100%{transform:none}84%,86%{transform:translateY(96px)}}'
             '.eye{animation:eye 9s steps(1) infinite}@keyframes eye{0%,100%{opacity:1}36%{opacity:0}37.6%{opacity:1}61%{opacity:0}62.4%{opacity:1}64%{opacity:0}65.4%{opacity:1}}')
    dogs = f'<g class="up"><path fill="{SHADE}" d="{dots(her, at+3, top+3, dog, .7)}"/><path fill="{INK}" d="{dots(rest, at, top, dog, .7)}"/><path class="eye" fill="{INK}" d="{dots(pupils, at, top, dog, .7)}"/></g>'
    return svg(W, H, f'<clipPath id="c"><rect width="{W}" height="{H}" rx="36"/></clipPath><g clip-path="url(#c)">{card(W, H)}{words(name, left, y, k)}{dogs}</g>', name, style)

def cube(s, c, light=1.):
    """A block as she sheds them: a top, a left and a right face."""
    n = [int(c[i:i+2], 16) for i in (1, 3, 5)]; f = lambda k: '#'+''.join(f'{min(255, int(v*k)):02x}' for v in n); a, b = s*.87, s*.5
    return f'<path fill="{f(1.12)}" d="M0 {-s:g}L{a:g} {-b:g}L0 0L{-a:g} {-b:g}z"/><path fill="{f(.86)}" d="M{-a:g} {-b:g}L0 0V{s:g}L{-a:g} {b:g}z"/><path fill="{f(.62)}" d="M{a:g} {-b:g}L0 0V{s:g}L{a:g} {b:g}z"/>'
def one_shake():
    """One shake, from the hand to the glass and the speaker. The two bars are to one scale. The numbers are from docs/measurements.md."""
    W, H, X, L, R = 720, 1330, 84, 28, 392; ms = 8.4; out = [card(W, H, 40)]; text = lambda x, y, s, size=25, w=400, fill=INK, anchor='start': f'<text x="{x}" y="{y}" {SANS} font-size="{size}" font-weight="{w}" fill="{fill}" text-anchor="{anchor}">{s}</text>'
    out.append(words('One shake', X, 40, 7)); track = f'<path d="M50 150V728" stroke="{SHADE}" stroke-width="10" fill="none"/>'
    out.append(track)
    def stage(y, head, *lines):
        out.append(f'<circle cx="50" cy="{y}" r="17" fill="{INK}"/><circle cx="50" cy="{y}" r="7" fill="{LCD}"/>'); out.append(words(head, X, y-17, 4.4)); out.extend(text(X, y+52+i*34, s) for i, s in enumerate(lines))
    stage(164, '100 readings a second', 'The motion sensor says how hard the device is pushed', 'and how fast it turns.')
    stage(334, 'Is it a shake?', 'Three changes of direction within half a second, and', 'more push than turn. A tilt mostly turns: she lets it pass.')
    stage(504, '524 loose blocks', 'One for each dark pixel of her, with its own speed and', 'spin. They bounce off the glass and off each other.')
    top = 728; out.append(f'<path d="M50 {top-60}V{top-30}Q50 {top} 80 {top}H{W-160}Q{W-130} {top} {W-130} {top+30}V{top+52}M{L+150} {top}V{top+52}" stroke="{SHADE}" stroke-width="10" fill="none"/>')
    y = top+52; h = 390
    for x, w, head in ((L, 346, 'To the glass'), (R, 300, 'To the ear')): out.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="30" fill="{FRAME}"/>'); out.append(f'<path fill="{LCD}" d="{dots(cells(head)[0], x+24, y+28, 3.6, .7)}"/>')
    pale, mid = '#e9eedd', '#a9b295'
    def bar(x, y, a, b, colour, says, under):
        out.append(f'<rect x="{x}" y="{y}" width="{a*ms:g}" height="22" rx="5" fill="{colour}"/>'); b and out.append(f'<rect x="{x+a*ms:g}" y="{y+3}" width="{(b-a)*ms:g}" height="16" fill="{colour}" opacity=".45"/>')
        out.append(text(x, y-12, says, 27, 700, pale)); out.append(text(x, y+48, under, 21, 400, mid))
    bar(L+24, y+122, 13.5, 0, '#c9743f', '13.5 ms to draw', 'half the rows on each core'); bar(L+24, y+236, 23, 34, '#7c8fb8', '23 to 34 ms to send', 'while the next one is drawn')
    out.append(text(L+24, y+336, '42.5 pictures a second', 25, 700, LCD)); out.append(text(L+24, y+364, 'the slowest took 36.3 ms', 21, 400, mid))
    out += [text(R+24, y+110, '4 hardest hits', 27, 700, pale), text(R+24, y+140, 'of each step can sound:', 21, 400, mid), text(R+24, y+166, 'beads, and a few soft notes', 21, 400, mid),
            text(R+24, y+224, '28 voices', 27, 700, pale), text(R+24, y+254, 'in a small room, through', 21, 400, mid), text(R+24, y+280, 'one tiny speaker', 21, 400, mid), text(R+24, y+336, '0 gaps in the sound', 25, 700, LCD), text(R+24, y+364, 'in 30 minutes', 21, 400, mid)]
    out.append(text(W/2, H-104, 'In 30 minutes of everything she does, 73,729 pictures,', 23, 400, INK, 'middle')); out.append(text(W/2, H-72, 'none took over 60 ms. There is no 3D graphics hardware:', 23, 400, INK, 'middle')); out.append(text(W/2, H-40, 'the processor draws every block.', 23, 400, INK, 'middle'))
    ways = (f'M50 150V{top-30}Q50 {top} 80 {top}H{L+150}V{y+6}', f'M50 150V{top-30}Q50 {top} 80 {top}H{W-160}Q{W-130} {top} {W-130} {top+30}V{y+6}')
    for i in range(12):
        t = 4.2; out.append(f'<g class="go"><g>{cube(11+i%3*2, COAT[(i*3+i//4) % 4])}<animateTransform attributeName="transform" type="rotate" from="0" to="{360 if i % 2 else -360}" dur="{1.6+i%4*.5}s" repeatCount="indefinite"/></g><animateMotion dur="{t}s" begin="{-i*t/12:.2f}s" repeatCount="indefinite" calcMode="spline" keyTimes="0;1" keySplines=".45 .05 .7 .95" path="{ways[i % 2]}"/></g>')
    # the frames go on top, so a block that arrives slips behind its edge
    return svg(W, H, ''.join(out), 'One shake, from the motion sensor to the screen and the speaker, with the time each part takes')
def all(folder, name):
    (folder/'title.svg').write_text(title(name)); (folder/'one-shake.svg').write_text(one_shake()); print('title.svg, one-shake.svg')
