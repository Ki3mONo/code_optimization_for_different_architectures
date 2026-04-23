import random

base_words = """
lorem ipsum dolor sit amet consectetur adipiscing elit sed do eiusmod tempor incididunt ut labore et dolore magna aliqua
ut enim ad minim veniam quis nostrud exercitation ullamco laboris nisi ut aliquip ex ea commodo consequat
duis aute irure dolor in reprehenderit in voluptate velit esse cillum dolore eu fugiat nulla pariatur
excepteur sint occaecat cupidatat non proident sunt in culpa qui officia deserunt mollit anim id est laborum
integer nec odio praesent libero sed cursus ante dapibus diam sed nisi nulla quis sem at nibh elementum imperdiet
duis sagittis ipsum praesent mauris fusce nec tellus sed augue semper porta mauris massa vestibulum lacinia arcu eget nulla
class aptent taciti sociosqu ad litora torquent per conubia nostra per inceptos himenaeos curabitur sodales ligula in libero
sed dignissim lacinia nunc curabitur tortor pellentesque nibh aenean quam in scelerisque sem at dolor maecenas mattis
proin ut ligula vel nunc egestas porttitor morbi lectus risus iaculis vel suscipit quis luctus non massa fusce ac turpis
quis ligula lacinia aliquet mauris ipsum nulla metus metus ullamcorper vel tincidunt sed euismod in nibh
""".split()

punct = [".", ",", "!", "?", ":", ";", "...", "---"]
spaces = [" ", "  ", "   ", "\t", "\n", "\n\n", " \n", "\t\t"]

def messy_word(w):
    r = random.random()
    if r < 0.2:
        return w.upper()
    if r < 0.4:
        return w.capitalize()
    return w

def make_chunk(target_chars=20000):
    out = []
    while sum(len(x) for x in out) < target_chars:
        w = messy_word(random.choice(base_words))
        out.append(w)

        if random.random() < 0.12:
            out.append(" ")
            out.append(w)

        if random.random() < 0.18:
            out.append(random.choice(punct))

        out.append(random.choice(spaces))

    return "".join(out)

def write_file(filename, size_mb):
    target = size_mb * 1024 * 1024
    written = 0
    with open(filename, "w", encoding="utf-8", newline="") as f:
        while written < target:
            chunk = make_chunk(50000)
            f.write(chunk)
            written += len(chunk.encode("utf-8"))

random.seed(12345)

write_file("input_1MB.txt", 1)
write_file("input_10MB.txt", 10)
write_file("input_100MB.txt", 100)

print("Wygenerowano: input_1MB.txt, input_10MB.txt, input_100MB.txt")