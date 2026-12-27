"""The README's "Play with her": which loops, in which order, and the words for people who cannot see them. The caption under each loop is
drawn into it, from the "# say" line of its script in films/."""
import re

LOOPS = [
    ('stroke', 'Stroke her: she shuts her eyes, leans into your finger, and hearts float up.'),
    ('lick', 'Get licked: she trots up, puts her paws on the glass and licks it with an enormous tongue. A finger wipes it off.'),
    ('belly', 'Rub her belly: she flops on her back, and a hind leg kicks while you keep rubbing.'),
    ('sneeze', 'Boop her nose: she sneezes and mists the glass.'),
    ('treat', 'Give a treat: two taps beside her, and she catches a small bone in the air.'),
    ('sleep', 'Tuck her in: a swipe down beside her, and she turns round, curls up and mists the glass with her breath.'),
    ('look-at-you', 'She watches you: the screen turns left and right, and her eyes stay on you.'),
    ('hang', 'Turn her over: upside down, she hangs from the frame by her claws.'),
    ('corners', 'Tilt her: she slides into the low corner and peeks over the edge.'),
    ('shake-out', 'Shake her out: the pixel dog tumbles round her LCD, bursts out of it and falls to pieces.'),
    ('ragdoll', 'Keep shaking: she flops about like a rag doll, then picks herself up.'),
    ('push', 'Push her in: a finger held on her presses her back into the LCD.'),
]


def picture(name, alt):
    return (f'<picture><source media="(prefers-reduced-motion: reduce)" srcset="docs/pictures/{name}-still.webp">'
            f'<img src="docs/pictures/{name}.webp" width="32%" alt="{alt}"></picture>')


def write(readme):
    text = readme.read_text()
    loops = '\n'.join(picture(*l) for l in LOOPS)
    text, n = re.subn(r'<!-- loops -->.*?<!-- /loops -->', lambda _: f'<!-- loops -->\n<p align="center">\n{loops}\n</p>\n<!-- /loops -->', text, count=1, flags=re.S)
    assert n == 1, 'the README needs <!-- loops --> and <!-- /loops -->'
    readme.write_text(text)
