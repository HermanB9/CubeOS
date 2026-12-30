"""Publish unmodified captures from CubeOS-Preview next to a local HTML viewer."""
from pathlib import Path
import shutil
import struct

root=Path(__file__).resolve().parents[1]
out=root/'release'
frames=out/'screens'
frames.mkdir(parents=True,exist_ok=True)
groups=[
    ('四面工作台 · 示例数据',[(30,'电脑性能'),(31,'训练中'),(32,'成功退出'),(33,'异常退出'),(34,'等待启动'),(35,'游戏副屏'),(36,'快捷控制台')]),
    ('浅色对比',[(0,'暖米白'),(37,'雾蓝'),(40,'薄荷绿'),(5,'暖米白 · 菜单'),(38,'雾蓝 · 菜单'),(41,'薄荷绿 · 菜单'),(31,'暖米白 · 训练'),(39,'雾蓝 · 训练'),(42,'薄荷绿 · 训练')]),
    ('花体星期',[(43,'周日'),(44,'周一'),(45,'周二'),(46,'周三'),(47,'周四'),(48,'周五'),(49,'周六')]),
    ('表盘',[(0,'极简时刻'),(1,'像素田园'),(2,'四季花环'),(3,'秒刻'),(4,'桌宠时钟')]),
    ('菜单与设置',[(5,'常用'),(6,'工具与媒体'),(7,'信息与系统'),(17,'快捷面板'),(20,'设置'),(26,'主题'),(25,'在线入口')]),
    ('体感乐园',[(8,'体感乐园'),(9,'摇骰子'),(10,'抛硬币'),(21,'迷宫选关'),(11,'重力迷宫 · 第六关')]),
    ('日常与陪伴',[(12,'专注'),(13,'鱼缸'),(14,'桌宠'),(16,'工作牌'),(18,'万年历'),(19,'下班倒计时'),(27,'闹钟'),(24,'电子相框'),(28,'录音')]),
    ('未连接时',[(15,'电脑监控'),(29,'天气'),(22,'行情'),(23,'科技新闻')])]
html="""<!doctype html><html lang="zh-CN"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>CubeOS · 界面图册</title>
<style>
*{box-sizing:border-box}body{background:radial-gradient(ellipse at 9% 38%,#ffceb7,transparent 52%),radial-gradient(ellipse at 98% 64%,#c4c8f6,transparent 59%),linear-gradient(145deg,#fff3dc,#fbe7ed 45%,#daf5ff) fixed;background-attachment:fixed;color:#262321;max-width:1280px;margin:auto;padding:40px 5vw;font:16px/1.55 "Microsoft YaHei UI",sans-serif}
h1{font-weight:500;font-size:clamp(28px,4vw,42px);margin:5px 0;letter-spacing:-1px}h1 span,small{color:#af3f1d}
small{font:600 14px monospace;letter-spacing:2px}p{color:#6f6863;margin:0 0 26px}
nav{display:flex;flex-wrap:wrap;gap:12px}a{color:#393630;text-decoration:none;padding:8px 18px;border-radius:32px;background:#ffffff70;backdrop-filter:blur(18px);box-shadow:inset 0 1px 2px #fff,0 5px 16px #5f456313}a:hover{background:#ede2ce;color:#af3f1d}
h2{margin-top:40px;border-top:1px solid #dbd4c9;padding-top:24px;font-size:21px}
section{display:grid;gap:22px;grid-template-columns:repeat(auto-fill,minmax(min(245px,100%),1fr))}
button{cursor:zoom-in;color:inherit;background:none;border:0;padding:0;font:inherit}
img{display:block;width:100%;aspect-ratio:1;border-radius:10%;outline:1px solid #ffffff95;box-shadow:0 7px 18px #3b355015;margin-bottom:12px}button:hover img{outline:2px solid #af3f1d}
dialog{color:#292728;background:#fffefa;border:1px solid #d9d1c7;border-radius:30px;padding:20px;max-width:96vw;text-align:center}
dialog::backdrop{background:#37322aaa}dialog img{width:min(480px,80vw,72vh);cursor:zoom-out}dialog button{cursor:pointer;padding:6px 16px;color:#af3f1d}
#g1+section{grid-template-columns:repeat(3,minmax(0,1fr));gap:clamp(10px,2vw,24px)}
#g1+section button{min-width:0;font-size:clamp(11px,2.5vw,16px)}
</style><body><small>ESP32-S3　/　480 × 480</small><h1><span>CubeOS</span> 流光玻璃</h1>
<p>50 张桌面模拟截图，监控指标为示例数据。点击放大，方向键切换，Esc 关闭。</p><nav>"""
html+=''.join(f'<a href="#g{g}">{name}</a>' for g,(name,_) in enumerate(groups))+'</nav>'
seen=set()
for g,(name,items) in enumerate(groups):
    html+=f'<h2 id="g{g}">{name}</h2><section>'
    for index,label in items:
        file=f'{index:02}.bmp'
        source=root/'.cache/frames'/file
        with source.open('rb') as f:
            header=f.read(54)
        assert header[:2]==b'BM' and struct.unpack_from('<ii',header,18)==(480,-480)
        assert source.stat().st_size==54+4*480*480
        shutil.copyfile(source,frames/file)
        html+=f'<button><img src="screens/{file}" loading="lazy" alt="{label}">{label}</button>'
        seen.add(index)
    html+='</section>'
assert seen==set(range(50))
html+="""<dialog><img alt=""><button>上一张</button><span></span><button>下一张</button><button>关闭</button></dialog>
<script>
const d=document.querySelector('dialog'),pic=d.querySelector('img'),buttons=d.querySelectorAll('button'),cards=[...document.querySelectorAll('section button')];
let pos=0;
function show(n){pos=(n+cards.length)%cards.length;const s=cards[pos].querySelector('img');pic.src=s.src;pic.alt=s.alt;d.querySelector('span').textContent=s.alt;if(!d.open)d.showModal()}
cards.forEach((b,n)=>b.onclick=()=>show(n));buttons[0].onclick=()=>show(pos-1);buttons[1].onclick=()=>show(pos+1);buttons[2].onclick=pic.onclick=()=>d.close();
d.onkeydown=e=>{if(e.key=='ArrowRight')show(pos+1);if(e.key=='ArrowLeft')show(pos-1)};d.onclick=e=>{if(e.target===d)d.close()};
</script></body></html>"""
(out/'CubeOS.html').write_text(html,encoding='utf-8')
print('Verified 50 captures and created offline gallery')
