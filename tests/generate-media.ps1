param([string]$Destination = "$PSScriptRoot/../build/media")
$ErrorActionPreference = 'Stop'
New-Item -ItemType Directory -Force -Path $Destination | Out-Null
function New-AlcorMediaSample {
    & ffmpeg -nostdin -v error -y @args
    if ($LASTEXITCODE -ne 0) { throw "FFmpeg failed ($LASTEXITCODE)" }
}
New-AlcorMediaSample -f lavfi -i 'testsrc2=size=1920x1080:rate=24:duration=6' -f lavfi -i 'sine=frequency=440:sample_rate=48000:duration=6' '-filter:a' 'volume=0.01' '-c:v' libx264 -preset ultrafast -crf 26 -threads 4 '-c:a' aac -movflags +faststart "$Destination/电影 2.mp4"
New-AlcorMediaSample -f lavfi -i 'testsrc2=size=1280x720:rate=24:duration=4' -f lavfi -i 'sine=frequency=660:sample_rate=48000:duration=4' '-filter:a' 'volume=0.01' '-c:v' libvpx-vp9 -deadline realtime -cpu-used 8 -threads 4 '-c:a' libopus "$Destination/电影 10.webm"
New-AlcorMediaSample -i "$Destination/电影 2.mp4" -an '-c:v' copy "$Destination/silent.mp4"
New-AlcorMediaSample -i "$Destination/电影 2.mp4" '-frames:v' 1 '-c:v' mjpeg "$Destination/照片 1.jpg"
New-AlcorMediaSample -i "$Destination/电影 2.mp4" '-frames:v' 1 '-c:v' libwebp "$Destination/照片 3.webp"
