# The prompt

First: the [photographs](your-dog.md#the-photographs) in `my-dog/photos`, and [`tools/preview.sh`](run-it.md#without-the-device) and [Blender](https://www.blender.org) working. Then open the repository in a coding agent, change the first line, and paste everything in the box.

It will stop after each stage and show you a picture. Say what is wrong in your own words, as you would to a friend: "her nose is too long", "he looks cross", "the patch goes over his eye, not under it". You do not need to know why.

```text
My dog is called NAME. The photos are in my-dog/photos.

Make the app show my dog instead of Lebu, ending with a film. I cannot model, so you do that. I know my dog, so I judge the likeness.
Read AGENTS.md, docs/your-dog.md, design/dogs/lebu.py and the three shorter cards beside it before you start.

Rules
- Work in stages A to G. After each one, show me the picture or the text it asks for, say in one line what you are least sure of, and stop until I answer.
- My photos stay on this computer apart from what you need to look at yourself. Never commit them, upload them or name them in a file that Git keeps. Everything private goes in my-dog/, which Git ignores.
- Do not change the app's C code or Lebu's own card. My dog is a new card, design/dogs/name.py (small letters), and a new drawing, design/dogs/name.txt.
- One Blender at a time. Judge drafts, not full renders, until stage F.
- Look at every picture you make before you show it to me, beside the photos. If it is plainly wrong, fix it first.
- Never say it looks like my dog. Ask me.

A. The facts. Look at every photo. Write my-dog/facts.md, one page:
   - proportions as fractions, measured in pixels on the straight front and side photos: eye spacing, muzzle width and ear width as parts of the head's width; muzzle length as a part of the head's length; head height as a part of sitting height
   - the ears: where they start, how they hang when relaxed, what they do when alert
   - the coat: length on the body, face, ears, legs and tail; smooth, silky, wiry or curly; each colour as it looks in the shade in daylight, not in the sun
   - a map of the markings: front, left side, right side, back, tail, each leg on its own. My dog's left is on the right of a front photo
   - eyes, nose, mouth: size, colour, the angle of the mouth
   - the three things a friend would know this dog by
   - what the photos do not show
   Do not guess: write "cannot see". Then show me the page and ask me to correct it.

B. The first card. Copy the nearest of the four cards to design/dogs/name.py and change it. A card says only where it differs from Lebu's; LEBU is there to start from, as in caramel.py. Work in this order: head and muzzle, ears (shape in SHAPE, how they hang in EARS), eyes and nose, body and legs, tail, then markings in white(), colours, coat.
   - Units are explained at the top of lebu.py: x to the dog's own left, y up, z towards the viewer. The model sits about 32 units high, ears included, and 11.6 pixels make a unit.
   - If you change the muzzle, move bridge, muzzle, chin, pad and nose together, and mouth and snout with them. SHAPE['fur'] holds the finer legs and paws for the fur; change those and the plain ones in parts together.
   - Keep where the ears are rooted, the neck, the elbows and the hips where they are unless you must: the skeleton in rig.py bends there.
   - White and very pale dogs: LIGHT no brighter than .85, or the fur has no form. Black dogs: DARK about .01; the coloured edge lights do the rest.
   - Set ODD_LEGS = False unless the right front leg is black down to white toes, as Lebu's is. Set NECK = 48 if the coat is short. Set LID to the colour of the skin round the eyes, and LID_LINE to something that shows against it.
   - A mark that belongs to neither colour goes in paint(). A beard, or feathers on the legs, go in grown().
   Then: python3 design/sheet.py name my-dog/sheet1.png --photos my-dog/photos --again
   Show me the sheet with your own list of what is off.

C. Two or three rounds. After each of my answers, change the card, draw the sheet again with --again, and show it with the one before beside it. Change few things at a time, and say which. What to watch, learnt on Lebu:
   - The mouth decides the mood. Corners up look smug, corners down look grumpy. A short, nearly flat line low on the muzzle is usually right.
   - Ears are the second thing people see, and the easiest to get too high, too long or too fluffy. Compare the outline alone.
   - Noses come out too oval, too shiny and too far forward. Check them from the side: a shorter muzzle leaves the nose floating.
   - Light patches spread. Check where the bib stops at the shoulders, and each leg against its own photo.
   - Speckles want to be fine. Bold ones make a Dalmatian.
   - Two versions that differ slightly are no use to me. If you are not sure, show me two that differ clearly, and say which you would pick.
   Stop when I say it is my dog. Three rounds is normal. More than five means the facts are wrong: go back to A.

D. Pixels and blocks.
   - Draw design/dogs/name.txt: 31 rows of exactly 36 characters, "." and "#". Look at Lebu's, lebu.txt, and at the front photo. It has to read as my dog at the size of a thumbnail: the shape of the ears, then the eyes, then one marking. Eyes are dark dots with light round them. Leave the light fur empty. At most 640 hashes; 350 to 550 look right.
   - Choose BLOCKS and LOOSE on the card, in screen colours from 0 to 255. LOOSE is seen on black, so a dark dog needs brighter ones.
   - python3 tools/dog_c.py name        puts both into the app. (This changes sprite.inc, sprite.txt and two palettes. It is the only change to the app, and `python3 tools/dog_c.py` puts Lebu back. Three of the tests hold Lebu's own pixels, so test_lcd, test_rattle and test_ragdoll may now fail: that is expected.)
   - DOG=name python3 tools/repack.py art/starter.pak my-dog/blocks.pak --blocks
   - tools/preview.sh my-dog/blocks.pak my-dog/blocks < tools/films/your-dog.txt
   Show me the four pictures it takes: the pixels, the loose blocks, the block dog, and the change to fur, which is still Lebu's. Correct them with me until all of them are the same dog.

E. The movements. They come free from the shared skeleton, but they were made to Lebu's measurements.
   - python3 design/sheet.py name my-dog/poses.png --poses --again
   - python3 design/sheet.py name my-dog/tilts.png --tilts
   Look closely at each of these, and tell me what you found:
     paws on the glass: do both lie flat, and neither float nor go through?
     tongue on the glass: does it come out of the mouth, and does the nose stay behind the glass?
     claws on the frame: do the paws reach the line they hang from, 48 pixels from the top?
     curled up: is the nose on the tail, and does no ear stick through the floor or the body?
     sneeze: does the nose stay on the face?
     lying down, on her back: does the belly stay above the floor, and do the legs not cross through it?
     eyes shut (leaning, sneezing, curled up): under a short coat the eyeballs bulge. Make the eye's radius in SHAPE a little smaller, or its z a little less.
     hanging: a short coat shows thin, stretched arms. It is meant to look silly, not painful. If it does, lengthen LENGTH['legs'].
     the head tilt: is there a line across the neck, or an ear left behind? NECK is for that.
     every pose: hanging ears that pass through the cheeks. A little is fine.
   Fix what you can on the card. If a pose needs its own number, it is in design/rig.py (sitting, lying, curling) or design/moves.py (the glass and the edge). Tell me before you touch those: they are shared by every dog.
   Then make the first film with real fur, about five minutes:
     DOG=name python3 design/render_all.py my-dog/first body:0:0 blink:0:0 blink:0:1 tilt $(for w in -24 -16 -8 0 8 16 24; do echo tail:$w:0; done) --samples 24
     DOG=name python3 tools/repack.py art/starter.pak my-dog/first.pak --blocks --add my-dog/first
     tools/preview.sh my-dog/first.pak my-dog/first-film < tools/films/your-dog-first.txt
     python3 tools/film.py my-dog/first-film my-dog/first.mp4 --script tools/films/your-dog-first.txt
   Show me the film.

F. Everything. Only when I have said yes to the film.
   - Tell me how long it will take on this computer, from the time a few of the pictures above took. There are 1,334, and she renders by herself. Keep the computer awake.
   - DOG=name python3 design/render_all.py my-dog/all --everything        stops and carries on: run it again and it does what is missing.
   - DOG=name python3 tools/pack.py my-dog/all/pack2 my-dog/core.pak --sounds firmware/sounds
   - DOG=name python3 tools/pack.py my-dog/all/full2 my-dog/full.pak --full
   - If a pack is too large, --quality -6 takes a little off every picture.
   - tools/preview.sh my-dog/full.pak my-dog/film < tools/readme/films/film.txt, then tools/film.py with the same script, as above.
   Watch the film yourself first, frame by frame where she touches the glass. Then show me.

G. The device, if I have one. Ask me. docs/run-it.md has the steps: LEBU_PAK=my-dog/core.pak tools/dev.sh install, then tools/dev.sh push my-dog/full.pak. Only one program may talk to the device at a time. If it goes quiet after an install, ask me what the screen shows before you do anything else.

Start with A.
```

## If you would rather do it by hand

The same stages work without an agent. The card is plain Python with a comment on every line, and `design/sheet.py` is the whole loop: change a number, draw the sheet, look.
