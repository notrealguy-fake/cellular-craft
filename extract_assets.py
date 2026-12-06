#!/usr/bin/env python3
"""
Extract textures and sounds from Minecraft 26.3 server.jar
Uses the asset index (34.json) to locate and extract assets from objects/
"""

import json
import os
import shutil
import zipfile

def extract_textures():
    """Extract block and item textures from 26.3.jar"""
    jar_path = r'C:\Users\Lenovo\AppData\Roaming\.minecraft\versions\26.3\26.3.jar'
    output_dir = r'C:\Users\Lenovo\Documents\C-MC (Cellular Craft)\assets'
    
    if not os.path.exists(jar_path):
        print(f"JAR not found: {jar_path}")
        return
    
    os.makedirs(os.path.join(output_dir, 'textures', 'block'), exist_ok=True)
    os.makedirs(os.path.join(output_dir, 'textures', 'item'), exist_ok=True)
    
    with zipfile.ZipFile(jar_path, 'r') as zf:
        count_block = 0
        count_item = 0
        
        for name in zf.namelist():
            if name.startswith('assets/minecraft/textures/block/') and name.endswith('.png'):
                filename = os.path.basename(name)
                dst = os.path.join(output_dir, 'textures', 'block', filename)
                with open(dst, 'wb') as f:
                    f.write(zf.read(name))
                count_block += 1
            elif name.startswith('assets/minecraft/textures/item/') and name.endswith('.png'):
                filename = os.path.basename(name)
                dst = os.path.join(output_dir, 'textures', 'item', filename)
                with open(dst, 'wb') as f:
                    f.write(zf.read(name))
                count_item += 1
        
        print(f'Extracted {count_block} block textures, {count_item} item textures')


def extract_sounds():
    """Extract sounds from asset index 34.json"""
    index_path = r'C:\Users\Lenovo\AppData\Roaming\.minecraft\assets\indexes\34.json'
    objects_dir = r'C:\Users\Lenovo\AppData\Roaming\.minecraft\assets\objects'
    output_dir = r'C:\Users\Lenovo\Documents\C-MC (Cellular Craft)\assets\sounds'
    
    if not os.path.exists(index_path):
        print(f"Index not found: {index_path}")
        return
    
    os.makedirs(os.path.join(output_dir, 'block'), exist_ok=True)
    os.makedirs(os.path.join(output_dir, 'item'), exist_ok=True)
    os.makedirs(os.path.join(output_dir, 'entity'), exist_ok=True)
    os.makedirs(os.path.join(output_dir, 'ambient'), exist_ok=True)
    
    with open(index_path, 'r') as f:
        index = json.load(f)
    
    count_block = 0
    count_item = 0
    count_entity = 0
    count_ambient = 0
    
    for path, info in index.get('objects', {}).items():
        hash_val = info['hash']
        obj_path = os.path.join(objects_dir, hash_val[:2], hash_val)
        
        if not os.path.exists(obj_path):
            continue
        
        if 'sounds/block/' in path and path.endswith('.ogg'):
            filename = os.path.basename(path)
            dst = os.path.join(r'C:\Users\Lenovo\Documents\C-MC (Cellular Craft)\assets\sounds\block', filename)
            shutil.copy2(obj_path, dst)
            count_block += 1
        elif 'sounds/item/' in path:
            filename = os.path.basename(path)
            dst = os.path.join(r'C:\Users\Lenovo\Documents\C-MC (Cellular Craft)\assets\sounds\item', filename)
            shutil.copy2(obj_path, dst)
            count_item += 1
        elif 'sounds/entity/' in path:
            filename = os.path.basename(path)
            dst = os.path.join(r'C:\Users\Lenovo\Documents\C-MC (Cellular Craft)\assets\sounds\entity', filename)
            shutil.copy2(obj_path, dst)
            count_entity += 1
        elif 'sounds/ambient/' in path or 'sounds/music/' in path:
            filename = os.path.basename(path)
            dst = os.path.join(r'C:\Users\Lenovo\Documents\C-MC (Cellular Craft)\assets\sounds\ambient', filename)
            shutil.copy2(obj_path, dst)
            count_ambient += 1
    
    print(f'Extracted {count_block} block sounds, {count_item} item sounds, {count_entity} entity sounds')


if __name__ == '__main__':
    import json
    import os
    import shutil
    import zipfile
    
    print("=== Extracting Minecraft 26.3 Assets ===")
    extract_textures()
    extract_sounds()
    print("Done!")