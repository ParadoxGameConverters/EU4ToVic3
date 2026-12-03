p="culture_map.txt"
raw=open(p,"rb").read(); bom=raw[:3]==b"\xef\xbb\xbf"
t=raw.decode("utf-8-sig")
nl="\r\n" if "\r\n" in t else "\n"
subs=[("link = { vic3 = north_caucasian eu4 = dagestani eu4 = dagestani_PER eu4 = avar eu4 = avar_culture eu4 = caucasian_albanian eu4 = ossetian }",
"link = { vic3 = dagestani eu4 = dagestani eu4 = dagestani_PER eu4 = avar eu4 = avar_culture eu4 = caucasian_albanian }"+nl+"link = { vic3 = ossetian eu4 = ossetian }"),
("link = { vic3 = siberian eu4 = siberian eu4 = khanty eu4 = chukchi eu4 = mansi eu4 = nenet eu4 = nivkh eu4 = selkup eu4 = kamchatkan }",
"link = { vic3 = chukchi eu4 = chukchi eu4 = kamchatkan eu4 = nivkh }"+nl+"link = { vic3 = ugrian eu4 = khanty eu4 = mansi }"+nl+"link = { vic3 = evenki eu4 = siberian eu4 = nenet eu4 = selkup eu4 = eveni eu4 = evenki eu4 = tungus eu4 = oroqen }"),
("link = { vic3 = yakut eu4 = yakut eu4 = yukagyr eu4 = tungus eu4 = daur eu4 = eveni eu4 = evenki eu4 = oroqen eu4 = yukaghir eu4 = yeniseian }",
"link = { vic3 = yakut eu4 = yakut eu4 = yukagyr eu4 = daur eu4 = yukaghir eu4 = yeniseian }")]
for o,n in subs:
    assert t.count(o)==1, o
    t=t.replace(o,n)
open(p,"wb").write((b"\xef\xbb\xbf" if bom else b"")+t.encode("utf-8"))
print("ok")
