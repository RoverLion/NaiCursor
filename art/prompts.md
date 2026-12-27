# 角色动作图

使用内置 ImageGen 基于用户提供的奶龙全身图生成透明动作表。原创小蓝企鹅使用独立文本描述。原始参考图不随发布包传递。打包脚本只切分、对齐与压缩各帧。

## Nailoong.png

Use case: identity-preserve. Using the supplied character image as the exact reference, generate a clean production 3D animation sprite atlas of this same chubby yellow mascot for a desktop cursor companion, ON A TRUE TRANSPARENT BACKGROUND. ONE RECTANGULAR LANDSCAPE PNG, aspect ratio 4:3. Very strict invisible grid of FOUR equal-width columns by THREE equal-height rows. EXACTLY TWELVE full body poses, one in the center of each square cell, full body with margins on all sides, never overlapping, no shadow, no frame or text, no props or marks. Same size and proportions in each cell, feet aligned. Keep the reference's tiny round head flowing smoothly into a very large pear-shaped golden yellow belly, palest cream belly patch, protruding round bright green eyes with black pupils, tiny straight comical mouth, brown gradient tips on hands and feet, soft matte 3D lighting. No clothes, no horns, no hair, no tail. Every figure faces right in a three-quarter view, looking towards the right, camera constant.
Top row is a continuous 4-frame walking cycle towards the RIGHT. Column 1 near leg striding fully forward, far arm forward. Column 2 feet passing, rear knee lifted. Column 3 far leg striding fully forward, near arm forward. Column 4 feet passing, near knee lifted. Dynamic arm pumping.
Middle row from left to right: 1 standing relaxed arms down looking right, 2 martial arts punch reaching right, 3 stretching BOTH hands forward to grab something to the right, 4 delighted head tipped back mouth wide open calling, both hands raised.
Bottom row left to right: 1 sitting on bottom legs out, looking ahead, 2 asleep lying horizontally on his belly resting his closed eyes on folded arms, 3 dizzy dazed sitting back on bottom, hands against head eyes crossed, 4 airborne happy leap wide spread arms and bent knees, joyful smile. Absolutely no writing, grid lines, ground shadows, background, borders or scenery.

## Penguin.png

Create a production animation sprite atlas for an original tiny chubby baby blue penguin desktop companion. A true transparent PNG. LANDSCAPE 4:3 canvas. Strict invisible grid of FOUR equal columns by THREE equal rows. Twelve separate, fully visible characters of equal scale, one centered in each square cell, plenty of transparent padding on all sides. No text, markings, props, symbols, motion lines, shadows or grid lines. Style: beautiful soft 3D plush toy render, bright rounded periwinkle-blue body, ivory face with huge dark glossy round eyes, tiny orange beak, orange feet, a little dark-blue cowlick tuft of hair, rosy pink cheeks and a tiny cherry red bowtie on neck. Strong clean readable silhouettes. Every figure faces RIGHT at the same 3/4 view looking right. Identical size, body proportions and lighting.
Top row 4 sequential frames walking briskly towards the RIGHT: 1 near foot forward and far flipper forward. 2 midstep, feet together rear knee lifted. 3 far foot forward and near flipper swinging forward. 4 midstep, near knee lifted.
Middle row: 1 standing idle flippers down, 2 stretching one flipper out to tap to the right, 3 reaching out both flippers forward to the right, 4 calling loudly with beak wide open and wings up.
Bottom row: 1 sitting resting both feet out, 2 sleeping lying flat on belly with eyes closed and head resting down, 3 dizzy sitting crossed eyes holding sides of head, 4 joyful leap in the air both wings spread. No border. Alpha transparent background.

## 音效

Sound 生成一声短促的卡通动物叫声，降混为单声道，采样率 24 kHz，去掉尾部静音。运行文件为 `dist/chirp.wav`。
