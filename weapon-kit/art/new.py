"""Create an independent weapon family or a small inherited variant."""
import argparse
import json
from pathlib import Path
import re
from shutil import copyfileobj


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("kind", choices=["family", "variant"])
    parser.add_argument("id", help="new recipe ID")
    parser.add_argument("--base", default="shotgun")
    args = parser.parse_args()
    root = Path(__file__).resolve().parent.parent
    catalog = {}
    for path in (root / "recipes").glob("*.json"):
        recipe = json.loads(path.read_text())
        catalog[recipe["id"]] = recipe
    if not re.fullmatch(r"[a-z][a-z_0-9]{0,47}", args.id):
        parser.error("use 1-48 lowercase letters, digits and underscores starting with a letter")
    if args.id in catalog or args.base not in catalog:
        parser.error("choose a new ID and an existing base recipe")
    spec = {"id": args.id, "extends": args.base}
    copies = []
    if args.kind == "family":
        spec = catalog[args.base].copy()
        if "extends" in spec or "library" not in spec:
            parser.error("start an independent family from a root recipe with its own Blender library")
        library = spec["library"]
        spec.update(id=args.id, library=args.id)
        for folder, suffix in (("art", ".blend"), ("assets", ".glb")):
            source = root / folder / (library + suffix)
            dest = root / folder / (args.id + suffix)
            if not source.is_file():
                parser.error(f"missing {source}")
            copies.append((source, dest))
    recipe = root / "recipes" / (args.id + ".json")
    for path in [recipe] + [dest for source,dest in copies]:
        if path.exists():
            parser.error(f"{path} already exists")
    for source, dest in copies:
        with source.open("rb") as src, dest.open("xb") as dst:
            copyfileobj(src, dst)
        print(dest)
    with recipe.open("x") as output:
        json.dump(spec, output, indent=2)
        output.write("\n")
    print(recipe)
    if copies:
        print(f"After editing the Blender file, run zig build export -- {args.id}")
    print(f"Preview with zig build preview -- {args.id}")


if __name__ == "__main__":
    main()
