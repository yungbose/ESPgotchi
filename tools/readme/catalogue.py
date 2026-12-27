"""The catalogue of what she does: one list, written into the README between its "loops" marks."""
import re
GROUPS = {
 'shake': [('shake-out', 'Shake her out', 'She rattles about in the LCD, then bursts out of it.', 'The device is shaken. The pixel dog tumbles inside the LCD and bursts into blocks.'),
           ('pour', 'Tilt', 'Her blocks pour to the low side.', 'Loose blocks slide from side to side as the device tilts.'),
           ('gather', 'Hold still', 'She gathers herself, one block short.', 'Blocks whirl up and become a block dog. One block is left on the floor.'),
           ('fur', 'Wait', 'The last one hops home, and her fur comes.', 'The last block hops into place, then blocks lift off and uncover a furry dog.'),
           ('ragdoll', 'Keep shaking', 'She goes limp. Stop, and she gets up.', 'Shaken hard, she turns into blocks and is thrown about like a rag doll, then flops and stands up.'),
           ('feed', 'Tap the bone', 'In the LCD she eats, and gets a heart back.', 'A tap on the bone icon: the pixel dog eats a bone and her third heart fills.')],
 'turn': [('corners', 'Tip her on a corner', 'She slides, and holds on to the edge.', 'The device tips to one side, then the other. She slides down and peeks over the edge.'),
          ('hang', 'Turn her upside down', 'She hangs from the frame by her claws.', 'Upside down, she hangs by her front paws from the frame of the LCD and swings.'),
          ('look-at-you', 'Turn the screen away', 'Her eyes stay on you.', 'The device turns left and right. Her head and eyes keep looking at the viewer.'),
          ('push', 'Press and hold on her', 'Block by block, she goes back in.', 'A finger is held on her. Blocks close over her fur and she is pixels again.')],
 'touch': [('stroke', 'Stroke her', 'Her fur parts, and she leans into your hand.', 'A finger strokes her. She closes her eyes, leans into it, and hearts float up.'),
           ('lick', 'Let her come to you', 'She licks the glass. Wipe it off.', 'She trots up, puts her paws on the glass and licks it with a huge tongue. A finger wipes the slime.'),
           ('treat', 'Tap twice beside her', 'She catches a treat.', 'Two taps beside her. She looks up and catches a small bone.'),
           ('sleep', 'Swipe down beside her', 'She curls up, and her breath mists the glass.', 'A swipe down beside her. She turns round once, curls up to sleep and breathes on the glass, until a tap wakes her.')]}

def cell(name, do, then, alt):
    return (f'<td width="50%" valign="top"><picture><source media="(prefers-reduced-motion: reduce)" srcset="docs/pictures/{name}-still.webp">'
            f'<img src="docs/pictures/{name}.webp" width="400" alt="{alt}"></picture><br><b>{do}</b><br>{then}</td>')
def write(readme):
    text = readme.read_text()
    for group, loops in GROUPS.items():
        rows = '\n'.join('<tr>\n' + '\n'.join(cell(*l) for l in loops[i:i + 2]) + '\n</tr>' for i in range(0, len(loops), 2))
        text, n = re.subn(rf'<!-- loops: {group} -->\n(?:<table>.*?</table>\n)?', lambda _: f'<!-- loops: {group} -->\n<table>\n{rows}\n</table>\n', text, count=1, flags=re.S)
        assert n == 1, group
    readme.write_text(text)
