import re
import os
import sys

emoji_pattern = re.compile(
    r'['
    r'\U0001F300-\U0001FAFF'  # emoticons
    r'\U00002600-\U000026FF'  # dingbats
    r'\U00002700-\U000027BF'  # dingbats
    r'\U00002B00-\U00002BFF'  # misc symbols
    r'\U0000FE0F'            # variation selector
    r'\U0000200D'           # zero width joiner
    r']',
    flags=re.UNICODE
)

def find_emoji_in_file(path):
    try:
        with open(path, 'r', encoding='utf-8') as f:
            content = f.read()
            if emoji_pattern.search(content):
                return True
    except Exception as e:
        pass
    return False

def main():
    root = '/home/coder/Program/yubi'
    files = []
    for dirpath, dirnames, filenames in os.walk(root):
        for f in filenames:
            if f.endswith(('.cpp') or f.endswith('.h') or f.endswith('.c') or f.endswith('.py') or f.endswith('.sh') or f.endswith('.md') or f.endswith('.txt')):
                files.append(os.path.join(dirpath, f))
    found = []
    for f in files:
        if find_emoji_in_file(f):
            found.append(f)
    if found:
        print("Files with emoji:")
        for f in found:
            print(f)
    else:
        print("No emoji found.")

if __name__ == '__main__':
    main()