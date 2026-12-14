# Vietnamese translation glossary

The terms that repeat in the Vietnamese translation (code `vi`), so that they always say the same thing. It covers both
the engine's texts (`packages/content/packs/game/localization/vi/`) and the original's texts
(`packages/content/packs/vi-translation/text/vi/`, the same flow as Spanish: [Translating the original's
texts](translate.md)). A new term that repeats is added here with the translation that first uses it.

## Decisions

1. Standard modern Vietnamese, friendly and simple, like a children's adventure game: short sentences, everyday words.
   Unicode NFC (precomposed letters).
2. The player is 'bạn' in menus and narration; characters use natural pronouns for their role and keep them consistent:
   elders (Jijimon) say 'ta' and call the player 'cháu'; friends and peers 'mình'/'tớ' and 'cậu'; shopkeepers 'tôi' and
   'quý khách'/'bạn'; villains 'ta' and 'ngươi'. Menu commands are short verbs (Lưu, Hủy, Chọn).
3. Digimon species names and character names stay in English, Latin letters, typos included. Vietnamese does not
   inflect, so they slot in as is.
4. Technique (move) names stay in English.
5. The common noun Digimon stays 'Digimon' (no plural form; use 'các Digimon', 'những Digimon').
6. HP, MP and Bits stay as is (300 Bits). Tamer stays 'Tamer' (the genre's word). Overdell stays as is. Numbers keep the
   original's figures.
7. Item, place, medal, tournament and music names are translated with our own words (lists below); every text that names
   an item or place uses exactly these names.
8. Typography: “curly double quotes” where the text quotes, three dots ... like the original, capitals kept where the
   original uses them (Vietnamese capitals keep their diacritics: ĐẤU TRƯỜNG).
9. Fit: Vietnamese runs ~10-30% longer than English in characters. Items about 12 characters, story lines 30 columns
   (each letter with its diacritics counts as one), 4 rows. Shorten with a synonym, never cut a word or drop diacritics.
10. Plurals in engine strings: Vietnamese has no plural; write the same word in both forms ({days:ngày|ngày}) or leave
    the word out.
11. The speaker line `{color:7}<name> {color:1}\n` is copied exactly; tags, placeholders and control codes kept exactly.

## Terms

| English | Tiếng Việt |
|---|---|
| Digimon | Digimon |
| partner | bạn đồng hành (short: đồng hành) |
| Tamer | Tamer |
| Digivolve / digivolution | tiến hóa / sự tiến hóa (Digivolve to X: Tiến hóa thành X) |
| Digi-Egg | Trứng Digi |
| raise | nuôi dưỡng |
| hunger / full | đói / no |
| tiredness | mệt mỏi |
| discipline (Disc.) | kỷ luật (KL) |
| happiness | vui vẻ / hạnh phúc |
| weight | cân nặng |
| life / lifespan | tuổi thọ |
| virus (Vir.) | virus |
| sick / sickness | ốm / bệnh |
| injury / wound | bị thương / vết thương |
| status errors | trạng thái xấu |
| coma | hôn mê |
| poison / confusion / stun / flat | trúng độc / rối loạn / choáng / bẹp |
| potty / toilet | nhà vệ sinh |
| poop | phân (bãi phân) |
| rest / sleep | nghỉ / ngủ |
| training | tập luyện |
| medal | huy chương |
| card (Digimon card) | thẻ |
| Bits | Bits |
| evolution tree | cây tiến hóa |
| HP | HP |
| MP | MP |
| Offense (Off) | Tấn công (Công) |
| Defense (Def) | Phòng thủ (Thủ) |
| Speed | Tốc độ (Tốc) |
| Brains | Trí tuệ (Trí) |
| technique / tech | chiêu thức (chiêu) |
| finisher / final technique | tuyệt chiêu |
| mastered / unmastered | đã thành thạo / chưa thành thạo |
| battle | trận đấu |
| Run! | Chạy đi! |
| Attack! | Tấn công! |
| Your Call / Auto | Tùy em / Tự động |
| Moderate | Vừa phải |
| Distance | Giữ khoảng cách |
| Defensive / Defense! | Phòng thủ / Phòng thủ! |
| Change | Đổi / Đổi đi! |
| Change target! | Đổi mục tiêu! |
| Hang in there! | Cố lên! |
| Give it all you got! | Dốc hết sức! |
| item | vật phẩm (đồ) |
| Use / Move / Sort / Drop | Dùng / Chuyển / Xếp / Bỏ |
| recovery | hồi phục |
| floppy / disk | đĩa mềm / đĩa |
| chip | chip |
| mushroom | nấm |
| berry | dâu (quả mọng) |
| meat | thịt |
| bait | mồi câu |
| fishing rod | cần câu |
| key | chìa khóa (short: chìa) |
| tournament | giải đấu |
| cup | cúp |
| grade | hạng |
| arena | đấu trường |
| recruit / join the city | gia nhập thành phố |
| prosperity | sự phồn thịnh |
| shop | cửa hàng |
| Item Keeper / storage | kho đồ |
| New game / Continue | Trò chơi mới / Tiếp tục |
| Save / Load / Delete / Copy | Lưu / Tải / Xóa / Sao chép |
| Memory Card | thẻ nhớ |
| slot | ô |
| Select / Cancel | Chọn / Hủy |
| Yes / No | Có / Không |
| Pause | Tạm dừng |
| Name | Tên |
| Player | Người chơi |
| Options | Tùy chọn |
| Skin (UI) | giao diện |
| Room (online) | phòng |
| Host / Guest | chủ phòng / khách |
| Co-op | co-op (chơi cùng) |
| Directional Pad | phím hướng |
| Press X | Nhấn X |
| stages Fresh/In-Training/Rookie/Champion/Ultimate/Mega | Sơ sinh / Ấu thơ / Trưởng thành / Thành thục / Hoàn thiện / Tối thượng |
| canonical stages Digi-Egg/Baby I/Baby II/Child/Adult/Perfect/Ultimate/Super Ultimate | Trứng Digi / Sơ sinh I / Sơ sinh II / Ấu thơ / Trưởng thành / Hoàn thiện / Tối thượng / Siêu tối thượng |
| File City | Thành phố File |
| File Island | Đảo File |
| Toy Town | Thị trấn Đồ Chơi |
| Factorial Town | Thị trấn Factorial |
| Mt. | núi |
| Dimensional Key Chain | Móc khóa không gian |
| Speedy Time Zone | Vùng Tốc độ |
| Iceberg Beach | Bãi biển Băng trôi |
| Jijimon, Agumon, ... (all Digimon/character names) | unchanged, Latin |
| Tamer level | cấp Tamer |
| Year / Day | Năm / Ngày |
| Protagonist (species title boys) | Nhân vật chính |
| Market Manager (species title tens) | Quản lý chợ |
| specialties Fire/Battle/Air/Earth/Ice/Mech/Filth | LỬA / CHIẾN / KHÍ / ĐẤT / BĂNG / MÁY / BẨN |

## Level titles

Nghiệp dư, Tập sự, Mới bắt đầu, Trung cấp, Cao cấp, Kỳ cựu, Hạng nhất, Siêu cấp, Bậc thầy, Thiên tài, Huyền thoại.

## Items

| English | Tiếng Việt |
|---|---|
| sm.recovery | Hồi phục nhỏ |
| med.recovery | Hồi phục vừa |
| lrg.recovery | Hồi phục lớn |
| sup.recovery | Siêu hồi phục |
| MP Floppy | Đĩa mềm MP |
| Medium MP | MP vừa |
| Large MP | MP lớn |
| Double flop | Đĩa đôi |
| Various | Đa năng |
| Omnipotent | Toàn năng |
| Protection | Bảo vệ |
| Restore | Hồi sinh |
| Sup.restore | Siêu hồi sinh |
| Bandage | Băng gạc |
| Medicine | Thuốc |
| Off. Disk | Đĩa Công |
| Def. Disk | Đĩa Thủ |
| Hispeed dsk | Đĩa Tốc |
| Omni Disk | Đĩa Omni |
| S.Off.disk | S.Đĩa Công |
| S.Def.disk | S.Đĩa Thủ |
| S.speed.disk | S.Đĩa Tốc |
| Auto Pilot | Tự lái |
| Off. Chip | Chip Công |
| Def. Chip | Chip Thủ |
| Brain Chip | Chip Trí |
| Quick Chip | Chip Tốc |
| HP Chip | Chip HP |
| MP Chip | Chip MP |
| DV Chip A | Chip DV A |
| DV Chip D | Chip DV D |
| DV Chip E | Chip DV E |
| Port. potty | Bô xách tay |
| Trn. manual | Sổ tập luyện |
| Rest pillow | Gối nghỉ |
| Enemy repel | Xua địch |
| Enemy bell | Chuông địch |
| Health shoe | Giày khỏe |
| Meat | Thịt |
| Giant Meat | Thịt khổng lồ |
| Sirloin | Thăn bò |
| Supercarrot | Siêu cà rốt |
| Hawk radish | Củ cải ưng |
| Spiny green | Rau gai |
| Digimushrm | Nấm Digi |
| Ice mushrm | Nấm băng |
| Deluxmushrm | Nấm hảo hạng |
| Digipine | Dứa Digi |
| Blue apple | Táo xanh |
| Red Berry | Dâu đỏ |
| Gold Acorn | Hạt sồi vàng |
| Big Berry | Dâu to |
| Sweet Nut | Hạt ngọt |
| Super veggy | Siêu rau |
| Pricklypear | Lê gai |
| Orange bana | Chuối cam |
| Power fruit | Quả sức mạnh |
| Power Ice | Đá sức mạnh |
| Speed Leaf | Lá tốc độ |
| Sage Fruit | Quả hiền giả |
| Muscle Yam | Khoai cơ bắp |
| Calm berry | Dâu bình tâm |
| Digianchovy | Cá cơm Digi |
| Digisnapper | Cá hồng Digi |
| DigiTrout | Cá hồi Digi |
| Black trout | Cá hồi đen |
| Digicatfish | Cá trê Digi |
| Digiseabass | Cá vược Digi |
| Moldy Meat | Thịt mốc |
| Happymushrm | Nấm hạnh phúc |
| Chain melon | Dưa xích |
| Grey Claws | Vuốt xám |
| Fireball | Cầu lửa |
| Flamingwing | Cánh lửa |
| Iron Hoof | Móng sắt |
| Mono Stone | Đá Mono |
| Steel drill | Khoan thép |
| White Fang | Nanh trắng |
| Black Wing | Cánh đen |
| Spike Club | Chùy gai |
| Flamingmane | Bờm lửa |
| White Wing | Cánh trắng |
| Torn tatter | Giẻ rách |
| Electo ring | Vòng điện |
| Rainbowhorn | Sừng cầu vồng |
| Rooster | Gà trống |
| Unihorn | Sừng kỳ lân |
| Horn helmet | Mũ sừng |
| Scissor jaw | Hàm kéo |
| Fertilizer | Phân bón |
| Koga laws | Luật Koga |
| Waterbottle | Bình nước |
| North Star | Sao Bắc Đẩu |
| Red Shell | Vỏ sò đỏ |
| Hard Scale | Vảy cứng |
| Bluecrystal | Pha lê xanh |
| Ice crystal | Pha lê băng |
| Hair grower | Thuốc mọc tóc |
| Sunglasses | Kính râm |
| Metal part | Mảnh kim khí |
| Fatal Bone | Xương tử thần |
| Cyber part | Mảnh Cyber |
| Mega Hand | Tay Mega |
| Silver ball | Bi bạc |
| Metal armor | Giáp kim loại |
| Chainsaw | Cưa máy |
| Small spear | Giáo nhỏ |
| X Bandage | Băng gạc X |
| Ray Gun | Súng tia |
| Gold banana | Chuối vàng |
| Mysty Egg | Trứng bí ẩn |
| Red Ruby | Hồng ngọc |
| Beetlepearl | Ngọc bọ cánh |
| Coral charm | Bùa san hô |
| Moon mirror | Gương trăng |
| Blue Flute | Sáo xanh |
| old fishrod | Cần câu cũ |
| Amazing rod | Cần câu xịn |
| Leomonstone | Đá Leomon |
| Mansion key | Chìa dinh thự |
| Gear | Bánh răng |
| Rain Plant | Cây mưa |
| Steak | Bít tết |
| Frig Key | Chìa tủ lạnh |
| AS Decoder | Bộ giải mã |
| Giga Hand | Tay Giga |
| Noble Mane | Bờm quý tộc |
| Metalbanana | Chuối kim khí |

## Places

| English | Tiếng Việt |
|---|---|
| Native Forest | Rừng Nguyên Sinh |
| Coela Point | Mũi Coela |
| Dragon Eye Lake | Hồ Mắt Rồng |
| Drill Tunnel Entrance | Lối vào Đường hầm Khoan |
| Digimon Bridge | Cầu Digimon |
| Tropical Jungle | Rừng nhiệt đới |
| Mangrove Region | Vùng rừng ngập mặn |
| Path Thru Mt. Panorama | Đường qua núi Panorama |
| Entrance to File City | Lối vào Thành phố File |
| Mt. Panorama Plains | Đồng bằng núi Panorama |
| Foot of Mt. Panorama | Chân núi Panorama |
| Mt. Panorama Spore Area | Vùng bào tử núi Panorama |
| Drill Tunnel | Đường hầm Khoan |
| Drill Tunnel 2nd floor | Đường hầm Khoan tầng 2 |
| Drill Tunnel 3rd floor | Đường hầm Khoan tầng 3 |
| Residential Area | Khu dân cư |
| Underground Pond | Ao ngầm |
| Lava Cave | Hang dung nham |
| Overdell | Overdell |
| Overdell Cemetery | Nghĩa địa Overdell |
| Great Canyon Entrance | Lối vào Đại Hẻm Núi |
| Great Canyon Top Area | Đại Hẻm Núi: phía trên |
| Great Canyon Bridge | Cầu Đại Hẻm Núi |
| Fortress Entrance | Lối vào pháo đài |
| Great Canyon Bot. Area | Đại Hẻm Núi: phía dưới |
| Ogre Fortress | Pháo đài Ogre |
| Monochrome Shop | Cửa hàng Monochrome |
| Grey Lord's Mansion | Dinh thự Chúa tể Xám |
| Mansion Basement | Tầng hầm dinh thự |
| Underground Lab | Phòng thí nghiệm ngầm |
| Gear Savanna | Thảo nguyên Bánh Răng |
| Ancient Dino Region | Vùng Khủng long Cổ đại |
| Ancient Glacial Region | Vùng Băng hà Cổ đại |
| Ancient Speedy Region | Vùng Tốc độ Cổ đại |
| Freezeland | Xứ Băng Giá |
| Ice Sanctuary | Thánh địa Băng |
| Green Gym | Phòng tập Xanh |
| Leomon Ancestor's Cave | Hang Tổ tiên Leomon |
| Misty Trees | Rừng Sương Mù |
| Great Canyon | Đại Hẻm Núi |
| Freezeland | Xứ Băng Giá |
| Geko Swamp | Đầm lầy Geko |
| Volume Villa | Biệt thự Âm Lượng |
| File City | Thành phố File |
| Item Keeper | Kho đồ |
| Centar Clinic | Phòng khám Centar |
| Restaurant | Nhà hàng |
| Item Shop | Cửa hàng đồ |
| Jijimon's house | Nhà Jijimon |
| Secret Item Shop | Cửa hàng bí mật |
| Toy Town | Thị trấn Đồ Chơi |
| Secret Beach Cave | Hang bãi biển bí mật |
| Factorial Town | Thị trấn Factorial |
| Birdra Transport | Vận chuyển Birdra |
| Arena Lobby | Sảnh đấu trường |
| Treasure Hunt | Săn kho báu |
| Trash Mountain | Núi Rác |
| Sewer | Cống ngầm |
| Beetle Land | Xứ Bọ Cánh Cứng |
| Mt. Infinity | Núi Vô Cực |
| Digimon Curling | Curling Digimon |
| Toy Mansion | Dinh thự Đồ Chơi |
| Costume House | Nhà Trang Phục |
| Robot House | Nhà Người Máy |
| Mansion 2nd floor | Dinh thự tầng 2 |
| Mansion Attic | Gác mái dinh thự |
| Mansion Basement | Tầng hầm dinh thự |
| Back Dimension | Chiều không gian ẩn |
| Kunemon's Bed | Giường Kunemon |
| Amida Forest | Rừng Amida |

## Tournaments

| English | Tiếng Việt |
|---|---|
| Grade D | Hạng D |
| Grade C | Hạng C |
| Grade B | Hạng B |
| Grade A | Hạng A |
| Grade S | Hạng S |
| Grade R | Hạng R |
| Version 1 Cup | Cúp Phiên bản 1 |
| Version 2 Cup | Cúp Phiên bản 2 |
| Version 3 Cup | Cúp Phiên bản 3 |
| Version 4 Cup | Cúp Phiên bản 4 |
| Version 0 Cup | Cúp Phiên bản 0 |
| Fire Cup | Cúp Lửa |
| Grapple Cup | Cúp Vật lộn |
| Thunder Wind Cup | Cúp Sấm Gió |
| Cool Cup | Cúp Băng Giá |
| Nature Cup | Cúp Thiên nhiên |
| Metalic Cup | Cúp Kim loại |
| Filth Cup | Cúp Dơ bẩn |
| Dino Cup | Cúp Khủng long |
| Wing Cup | Cúp Cánh |
| Animal Cup | Cúp Thú |
| Human Cup | Cúp Người |
| Beetle Cup | Cúp Bọ cánh cứng |

## Medals

| English | Tiếng Việt |
|---|---|
| Grade Cup | Cúp Hạng |
| Version Cup | Cúp Phiên bản |
| Type Cup | Cúp Hệ |
| Special Cup | Cúp Đặc biệt |
| 100 Times | 100 trận thắng |
| Technique Master | Bậc thầy chiêu thức |
| Digimon Master | Bậc thầy Digimon |
| Max Abilities | Chỉ số tối đa |
| Perfect Curling | Curling hoàn hảo |
| 100 Fish | 100 con cá |
| Ending | Kết thúc |
| Town Flourishing | Thành phố phồn thịnh |
| Card Complete | Đủ bộ thẻ |
| Bits Maxed | Bits tối đa |
| 10 Years | 10 năm |
