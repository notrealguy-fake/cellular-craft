import json
import os
import shutil

# Load the index
index_path = r'C:\Users\Lenovo\AppData\Roaming\.minecraft\assets\indexes\34.json'
objects_dir = r'C:\Users\Lenovo\AppData\Roaming\.minecraft\assets\objects'
output_dir = r'C:\Users\Lenovo\Documents\C-MC (Cellular Craft)\assets'

with open(index_path, 'r') as f:
    index = json.load(f)

os.makedirs(os.path.join(output_dir, 'textures', 'block'), exist_ok=True)
os.makedirs(os.path.join(output_dir, 'textures', 'item'), exist_ok=True)

count_block = 0
count_item = 0
count_other = 0

for path, info in index.get('objects', {}).items():
    hash_val = info['hash']
    obj_path = os.path.join(objects_dir, hash_val[:2], hash_val)
    
    if not os.path.exists(obj_path):
        continue
    
    if 'textures/block/' in path and path.endswith('.png'):
        filename = os.path.basename(path)
        dst = os.path.join(r'C:\Users\Lenovo\Documents\C-MC (Cellular Craft)\assets\textures\block', filename)
        shutil.copy2(os.path.join(os.path.dirname(obj_path), hash_val), dst)
        print(f'Copied block: {path}')
    elif 'textures/item/' in path:
        filename = os.path.basename(path)
        dst = os.path.join(output_dir, 'textures', 'item', filename)
        if os.path.exists(os.path.join(os.path.dirname(obj_path), hash_val)):
            shutil.copy2(obj_path, dst)
            print(f'Copied item: {path}')

print('Done!')