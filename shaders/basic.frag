#version 330 core
out vec4 FragColor;

in vec3 FragPos;
in vec3 Normal;
in vec2 TexCoord;

uniform vec3 viewPos;
uniform sampler2D ourTexture;

// 满足硬性要求：两个点光源
uniform vec3 lightPos[2]; 
uniform vec3 lightColor[2];

void main() {
    float ambientStrength = 0.2;
    vec3 ambient = ambientStrength * vec3(1.0, 1.0, 0.8); // 稍微带点黄的环境光

    vec3 result = vec3(0.0);
    
    // 循环计算两个光源
    for(int i = 0; i < 2; i++) {
        // 漫反射
        vec3 norm = normalize(Normal);
        vec3 lightDir = normalize(lightPos[i] - FragPos);
        float diff = max(dot(norm, lightDir), 0.0);
        
        // 距离衰减
        float distance = length(lightPos[i] - FragPos);
        float attenuation = 1.0 / (1.0 + 0.09 * distance + 0.032 * (distance * distance));
        
        vec3 diffuse = diff * lightColor[i] * attenuation;
        result += diffuse;
    }

    // 读取代码生成的纹理
    vec3 texColor = texture(ourTexture, TexCoord).rgb;
    result = (ambient + result) * texColor;

    // 雾效 (低恐元素之一)
    float fogStart = 4.0;
    float fogEnd = 15.0;
    float fogFactor = clamp((length(viewPos - FragPos) - fogStart) / (fogEnd - fogStart), 0.0, 1.0);
    vec3 fogColor = vec3(0.6, 0.5, 0.3); // 泛黄带点暗色的雾
    result = mix(result, fogColor, fogFactor);

    FragColor = vec4(result, 1.0);
}